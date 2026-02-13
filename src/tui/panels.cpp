// src/tui/panels.cpp
#include "tui/panels.hpp"

#include <ftxui/dom/elements.hpp>
#include <ftxui/screen/color.hpp>

#include <algorithm>
#include <iomanip>
#include <sstream>

using namespace ftxui;

namespace {

std::string format_price(Price price) {
  double dollars = static_cast<double>(price) / 10000.0;
  std::ostringstream oss;
  oss << std::fixed << std::setprecision(4) << dollars;
  return oss.str();
}

std::string format_quantity(uint64_t qty) {
  if (qty >= 1000000) {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(1) << (static_cast<double>(qty) / 1000000.0) << "M";
    return oss.str();
  } else if (qty >= 1000) {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(1) << (static_cast<double>(qty) / 1000.0) << "K";
    return oss.str();
  }
  return std::to_string(qty);
}

std::string format_timestamp(Timestamp ts) {
  // Timestamps are in microseconds since midnight (from LobsterParser)
  // Convert to HH:MM:SS.mmm
  double seconds = static_cast<double>(ts) / 1000000.0;

  int total_seconds = static_cast<int>(seconds);
  int hours = (total_seconds / 3600) % 24;
  int minutes = (total_seconds % 3600) / 60;
  int secs = total_seconds % 60;
  int millis = static_cast<int>((seconds - total_seconds) * 1000);

  std::ostringstream oss;
  oss << std::setfill('0') << std::setw(2) << hours << ":"
      << std::setw(2) << minutes << ":"
      << std::setw(2) << secs << "."
      << std::setw(3) << millis;
  return oss.str();
}

}  // anonymous namespace

Element render_bbo_panel(const OrderBook& book) {
  BBO bbo = book.get_bbo();

  std::string bid_str = "(empty)";
  std::string ask_str = "(empty)";
  std::string spread_str = "-";
  std::string mid_str = "-";

  if (bbo.bid_price.has_value()) {
    bid_str = format_price(*bbo.bid_price) + " x " + std::to_string(*bbo.bid_quantity);
  }
  if (bbo.ask_price.has_value()) {
    ask_str = format_price(*bbo.ask_price) + " x " + std::to_string(*bbo.ask_quantity);
  }
  if (bbo.bid_price.has_value() && bbo.ask_price.has_value()) {
    Price spread = *bbo.ask_price - *bbo.bid_price;
    spread_str = format_price(spread);
    double mid = (*bbo.bid_price + *bbo.ask_price) / 2.0 / 10000.0;
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(4) << mid;
    mid_str = oss.str();
  }

  return window(text(" BBO (Best Bid/Offer) ") | bold,
    vbox({
      hbox({text("■ ") | color(Color::Green), text("Best Bid: ") | bold, text(bid_str) | color(Color::Green)}),
      hbox({text("■ ") | color(Color::Red), text("Best Ask: ") | bold, text(ask_str) | color(Color::Red)}),
      separator(),
      hbox({text("Spread: "), text(spread_str)}),
      hbox({text("Midpoint:    "), text(mid_str)}),
    })
  );
}

Element render_depth_chart(const OrderBook& book, size_t levels, int bar_width) {
  auto bids = book.get_depth(Side::BID, levels);
  auto asks = book.get_depth(Side::ASK, levels);

  // Find max quantity for scaling
  Quantity max_qty = 1;
  for (const auto& lvl : bids) max_qty = std::max(max_qty, lvl.quantity);
  for (const auto& lvl : asks) max_qty = std::max(max_qty, lvl.quantity);

  Elements rows;

  // Asks (worst to best, so reversed)
  for (int i = static_cast<int>(asks.size()) - 1; i >= 0; --i) {
    const auto& lvl = asks[static_cast<size_t>(i)];
    int bar_len = static_cast<int>((static_cast<double>(lvl.quantity) / max_qty) * bar_width);
    bar_len = std::max(1, bar_len);

    rows.push_back(hbox({
      text(format_price(lvl.price)) | size(WIDTH, EQUAL, 10),
      text(" "),
      text(std::string(static_cast<size_t>(bar_len), '#')) | color(Color::Red),
      text(" " + std::to_string(lvl.quantity)) | dim,
    }));
  }

  // Separator between asks and bids
  if (!asks.empty() || !bids.empty()) {
    rows.push_back(separator());
  }

  // Bids (best to worst)
  for (const auto& lvl : bids) {
    int bar_len = static_cast<int>((static_cast<double>(lvl.quantity) / max_qty) * bar_width);
    bar_len = std::max(1, bar_len);

    rows.push_back(hbox({
      text(format_price(lvl.price)) | size(WIDTH, EQUAL, 10),
      text(" "),
      text(std::string(static_cast<size_t>(bar_len), '#')) | color(Color::Green),
      text(" " + std::to_string(lvl.quantity)) | dim,
    }));
  }

  if (rows.empty()) {
    rows.push_back(text("(empty book)") | dim | center);
  }

  return window(text(" Depth ") | bold, vbox(rows));
}

Element render_trades_panel(const TradeLog& trade_log, size_t max_trades) {
  auto trades = trade_log.recent(max_trades);

  Elements rows;

  // Header
  rows.push_back(hbox({
    text("Time") | size(WIDTH, EQUAL, 13) | bold,
    text("  "),
    text("Price") | size(WIDTH, EQUAL, 10) | bold,
    text("  "),
    text("Qty") | bold,
  }));
  rows.push_back(separator());

  if (trades.empty()) {
    rows.push_back(text("(no trades yet)") | dim | center);
  } else {
    for (const auto& fill : trades) {
      rows.push_back(hbox({
        text(format_timestamp(fill.timestamp)) | size(WIDTH, EQUAL, 13),
        text("  "),
        text(format_price(fill.price)) | size(WIDTH, EQUAL, 10),
        text("  "),
        text(std::to_string(fill.quantity)),
      }));
    }
  }

  // Footer with totals
  rows.push_back(separator());
  rows.push_back(hbox({
    text("Total: "),
    text(std::to_string(trade_log.total_count())) | bold,
    text(" trades | Vol: "),
    text(format_quantity(trade_log.total_volume())) | bold,
    text(" shares"),
  }));

  return window(text(" Trades ") | bold, vbox(rows));
}

Element render_status_bar(const ReplayState& state) {
  double progress = state.progress();
  size_t current = state.current_msg.load();
  size_t total = state.total_msgs;
  double speed = state.get_speed();
  bool paused = state.is_paused();
  bool finished = state.is_finished();

  std::string status_text;
  if (finished) {
    status_text = "FINISHED";
  } else if (paused) {
    status_text = "PAUSED";
  } else {
    status_text = "RUNNING";
  }

  std::ostringstream speed_oss;
  speed_oss << std::fixed << std::setprecision(0) << speed << "x";

  std::string msg_str = format_quantity(current) + "/" + format_quantity(total);

  return window(text(" Status ") | bold,
    vbox({
      hbox({
        text("["),
        gauge(static_cast<float>(progress)) | flex,
        text("] "),
        text(std::to_string(static_cast<int>(progress * 100)) + "%") | size(WIDTH, EQUAL, 4),
        text("  Msg: ") | dim,
        text(msg_str),
        text("  Speed: ") | dim,
        text(speed_oss.str()) | bold,
        text("  "),
        text(status_text) | bold | (paused ? color(Color::Yellow) : (finished ? color(Color::Cyan) : color(Color::Green))),
      }),
      separator(),
      hbox({
        text("[Space]") | bold,
        text(" Pause  "),
        text("[+/-]") | bold,
        text(" Speed  "),
        text("[R]") | bold,
        text(" Restart  "),
        text("[Q]") | bold,
        text(" Quit"),
      }) | center,
    })
  );
}
