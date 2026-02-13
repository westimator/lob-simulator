// src/main_tui.cpp - TUI dashboard executable
#include "lobster_parser.hpp"
#include "order_book.hpp"
#include "trade_log.hpp"
#include "replay_state.hpp"
#include "tui/tui_dashboard.hpp"

#include <iostream>
#include <string>
#include <thread>
#include <chrono>
#include <cstdlib>

namespace {

void print_usage(const char* program_name) {
  std::cerr << "Usage: " << program_name << " <command> [options]\n\n"
            << "Commands:\n"
            << "  replay <messages.csv> [options]\n"
            << "      Replay LOBSTER message data with TUI visualization.\n"
            << "\n"
            << "Options:\n"
            << "  --validate <book.csv>   Compare final book state against snapshot file.\n"
            << "  --speed <multiplier>    Replay speed multiplier (default: 10).\n"
            << "\n"
            << "Keyboard Controls:\n"
            << "  Space     Pause/resume replay\n"
            << "  +/-       Increase/decrease speed\n"
            << "  R         Restart replay\n"
            << "  Q         Quit\n"
            << "\n"
            << "Examples:\n"
            << "  " << program_name << " replay data/messages.csv\n"
            << "  " << program_name << " replay data/messages.csv --speed 100\n"
            << "  " << program_name << " replay data/messages.csv --validate data/book.csv\n";
}

} // namespace

int run_replay_tui(const std::string& message_file,
                   const std::string& validate_file,
                   double speed) {
  LobsterParser parser;
  OrderBook book;
  TradeLog trade_log;

  std::cout << "Loading messages from: " << message_file << "\n";
  auto messages = parser.parse_message_file(message_file);

  if (messages.empty() && parser.parse_errors() > 0) {
    std::cerr << "Error: Failed to parse message file.\n";
    return 1;
  }

  std::cout << "Parsed " << messages.size() << " messages. Starting TUI...\n";

  ReplayState state(messages.size());
  state.set_speed(speed);

  TuiDashboard tui(book, trade_log, state);

  std::thread replay_thread([&]() {
    while (!state.should_quit()) {
      double last_timestamp = 0.0;

      for (size_t i = 0; i < messages.size(); ++i) {
        if (state.should_quit()) break;

        // Check for restart request
        if (state.should_restart()) {
          book.clear();
          trade_log.clear();
          state.reset();
          tui.request_refresh();
          break;  // restart the outer loop
        }

        while (state.is_paused() && !state.should_quit() && !state.should_restart()) {
          std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }

        if (state.should_quit() || state.should_restart()) break;

        const auto& msg = messages[i];
        bool success = parser.apply_message(msg, book);

        if (success) {
          if (msg.type == LobsterEventType::VISIBLE_EXECUTION ||
              msg.type == LobsterEventType::HIDDEN_EXECUTION) {
            Fill fill(msg.order_id, msg.order_id, msg.price, msg.size,
                      static_cast<Timestamp>(msg.timestamp * 1000000));
            trade_log.record(fill);
          }
        }

        state.advance();
        tui.request_refresh();

        if (i > 0 && last_timestamp > 0 && msg.timestamp > last_timestamp) {
          double delay_seconds = (msg.timestamp - last_timestamp) / state.get_speed();
          if (delay_seconds > 0 && delay_seconds < 1.0) {
            int delay_us = static_cast<int>(delay_seconds * 1000000);
            std::this_thread::sleep_for(std::chrono::microseconds(delay_us));
          }
        }
        last_timestamp = msg.timestamp;
      }

      // Only mark finished if we completed without restart/quit
      if (!state.should_quit() && !state.should_restart()) {
        state.mark_finished();
        tui.request_refresh();

        // Wait for restart or quit after finishing
        while (!state.should_quit() && !state.should_restart()) {
          std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }

        // Handle restart after finish
        if (state.should_restart()) {
          book.clear();
          trade_log.clear();
          state.reset();
          tui.request_refresh();
        }
      }
    }
  });

  tui.run();

  state.request_quit();
  if (replay_thread.joinable()) {
    replay_thread.join();
  }

  if (!validate_file.empty()) {
    std::cout << "\n=== Validation ===\n";
    std::cout << "Loading book snapshot from: " << validate_file << "\n";

    constexpr size_t NUM_LEVELS = 10;
    auto snapshots = parser.parse_book_file(validate_file, NUM_LEVELS);

    if (snapshots.empty()) {
      std::cerr << "Error: Failed to parse book file or file is empty.\n";
      return 1;
    }

    const auto& final_snapshot = snapshots.back();
    bool valid = parser.validate_book(book, final_snapshot, NUM_LEVELS);

    if (valid) {
      std::cout << "Validation: PASSED - Book matches snapshot.\n";
    } else {
      std::cout << "Validation: FAILED - Book does not match snapshot.\n";
      return 1;
    }
  }

  return 0;
}

int main(int argc, char* argv[]) {
  if (argc < 2) {
    print_usage(argv[0]);
    return 1;
  }

  std::string command = argv[1];

  if (command == "replay") {
    if (argc < 3) {
      std::cerr << "Error: replay command requires a message file.\n\n";
      print_usage(argv[0]);
      return 1;
    }

    std::string message_file = argv[2];
    std::string validate_file;
    double speed = 10.0;

    for (int i = 3; i < argc; i++) {
      std::string arg = argv[i];
      if (arg == "--validate") {
        if (i + 1 >= argc) {
          std::cerr << "Error: --validate requires a file path.\n";
          return 1;
        }
        validate_file = argv[i + 1];
        i++;
      } else if (arg == "--speed") {
        if (i + 1 >= argc) {
          std::cerr << "Error: --speed requires a number.\n";
          return 1;
        }
        speed = std::atof(argv[i + 1]);
        if (speed <= 0) {
          std::cerr << "Error: --speed must be a positive number.\n";
          return 1;
        }
        i++;
      } else {
        std::cerr << "Error: Unknown option: " << arg << "\n";
        return 1;
      }
    }

    return run_replay_tui(message_file, validate_file, speed);

  } else if (command == "help" || command == "--help" || command == "-h") {
    print_usage(argv[0]);
    return 0;

  } else {
    std::cerr << "Error: Unknown command: " << command << "\n\n";
    print_usage(argv[0]);
    return 1;
  }
}
