// src/main.cpp - Simple CLI (no TUI)
#include "lobster_parser.hpp"
#include "order_book.hpp"

#include <iostream>
#include <string>
#include <iomanip>

namespace {

std::string format_price(Price price) {
  double dollars = static_cast<double>(price) / 10000.0;
  std::ostringstream oss;
  oss << std::fixed << std::setprecision(4) << dollars;
  return oss.str();
}

void print_usage(const char* program_name) {
  std::cerr << "Usage: " << program_name << " <command> [options]\n\n"
            << "Commands:\n"
            << "  replay <messages.csv> [options]\n"
            << "      Replay LOBSTER message data.\n"
            << "\n"
            << "Options:\n"
            << "  --validate <book.csv>   Compare final book state against snapshot file.\n"
            << "\n"
            << "Examples:\n"
            << "  " << program_name << " replay data/messages.csv\n"
            << "  " << program_name << " replay data/messages.csv --validate data/book.csv\n";
}

} // namespace

int run_replay(const std::string& message_file, const std::string& validate_file) {
  LobsterParser parser;
  OrderBook book;

  std::cout << "Loading messages from: " << message_file << "\n";
  auto messages = parser.parse_message_file(message_file);

  if (messages.empty() && parser.parse_errors() > 0) {
    std::cerr << "Error: Failed to parse message file.\n";
    return 1;
  }

  std::cout << "Parsed " << messages.size() << " messages";
  if (parser.parse_errors() > 0) {
    std::cout << " (" << parser.parse_errors() << " parse errors)";
  }
  std::cout << "\n\n";

  std::cout << "Replaying messages...\n";
  size_t orders_added = 0;
  size_t orders_cancelled = 0;
  size_t executions = 0;
  size_t apply_errors = 0;

  for (const auto& msg : messages) {
    bool success = parser.apply_message(msg, book);
    if (!success) {
      apply_errors++;
      continue;
    }

    switch (msg.type) {
      case LobsterEventType::SUBMISSION:
        orders_added++;
        break;
      case LobsterEventType::PARTIAL_CANCEL:
      case LobsterEventType::DELETION:
        orders_cancelled++;
        break;
      case LobsterEventType::VISIBLE_EXECUTION:
      case LobsterEventType::HIDDEN_EXECUTION:
        executions++;
        break;
      default:
        break;
    }
  }

  std::cout << "\n=== Replay Summary ===\n";
  std::cout << "Total messages processed: " << messages.size() << "\n";
  std::cout << "  - Orders added:    " << orders_added << "\n";
  std::cout << "  - Orders cancelled:" << orders_cancelled << "\n";
  std::cout << "  - Executions:      " << executions << "\n";
  if (apply_errors > 0) {
    std::cout << "  - Apply errors:    " << apply_errors << "\n";
  }

  std::cout << "\n=== Final Book State ===\n";
  BBO bbo = book.get_bbo();
  if (bbo.bid_price.has_value()) {
    std::cout << "Best Bid: " << format_price(*bbo.bid_price)
              << " x " << *bbo.bid_quantity << "\n";
  } else {
    std::cout << "Best Bid: (empty)\n";
  }
  if (bbo.ask_price.has_value()) {
    std::cout << "Best Ask: " << format_price(*bbo.ask_price)
              << " x " << *bbo.ask_quantity << "\n";
  } else {
    std::cout << "Best Ask: (empty)\n";
  }

  if (bbo.bid_price.has_value() && bbo.ask_price.has_value()) {
    Price spread = *bbo.ask_price - *bbo.bid_price;
    std::cout << "Spread:   " << format_price(spread) << "\n";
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

      std::cout << "\nExpected (from snapshot):\n";
      for (size_t i = 0; i < std::min(static_cast<size_t>(3), final_snapshot.levels.size()); i++) {
        const auto& lvl = final_snapshot.levels[i];
        std::cout << "  Level " << (i + 1) << ": "
                  << "Bid " << format_price(lvl.bid_price) << " x " << lvl.bid_size
                  << " | Ask " << format_price(lvl.ask_price) << " x " << lvl.ask_size << "\n";
      }

      std::cout << "\nActual (from replay):\n";
      auto bid_depth = book.get_depth(Side::BID, 3);
      auto ask_depth = book.get_depth(Side::ASK, 3);
      for (size_t i = 0; i < 3; i++) {
        std::cout << "  Level " << (i + 1) << ": ";
        if (i < bid_depth.size()) {
          std::cout << "Bid " << format_price(bid_depth[i].price) << " x " << bid_depth[i].quantity;
        } else {
          std::cout << "Bid (empty)";
        }
        std::cout << " | ";
        if (i < ask_depth.size()) {
          std::cout << "Ask " << format_price(ask_depth[i].price) << " x " << ask_depth[i].quantity;
        } else {
          std::cout << "Ask (empty)";
        }
        std::cout << "\n";
      }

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

    for (int i = 3; i < argc; i++) {
      std::string arg = argv[i];
      if (arg == "--validate") {
        if (i + 1 >= argc) {
          std::cerr << "Error: --validate requires a file path.\n";
          return 1;
        }
        validate_file = argv[i + 1];
        i++;
      } else {
        std::cerr << "Error: Unknown option: " << arg << "\n";
        return 1;
      }
    }

    return run_replay(message_file, validate_file);

  } else if (command == "help" || command == "--help" || command == "-h") {
    print_usage(argv[0]);
    return 0;

  } else {
    std::cerr << "Error: Unknown command: " << command << "\n\n";
    print_usage(argv[0]);
    return 1;
  }
}
