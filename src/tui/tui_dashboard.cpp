// src/tui/tui_dashboard.cpp
#include "tui/tui_dashboard.hpp"
#include "tui/panels.hpp"

#include <ftxui/component/component.hpp>
#include <ftxui/component/event.hpp>
#include <ftxui/dom/elements.hpp>

using namespace ftxui;

TuiDashboard::TuiDashboard(const OrderBook& book,
                           const TradeLog& trades,
                           ReplayState& state)
    : book_(book)
    , trades_(trades)
    , state_(state)
    , screen_(ScreenInteractive::Fullscreen())
{}

void TuiDashboard::run() {
  auto renderer = Renderer([this] {
    return render();
  });

  auto component = CatchEvent(renderer, [this](Event event) {
    return handle_event(event);
  });

  screen_.Loop(component);
}

void TuiDashboard::request_refresh() {
  screen_.PostEvent(Event::Custom);
}

Element TuiDashboard::render() {
  std::lock_guard<std::mutex> lock(render_mutex_);

  // Top row: BBO and Trades side by side (50-50 split)
  auto bbo = render_bbo_panel(book_);
  auto trades = render_trades_panel(trades_, 8);
  auto top_row = hbox({
    bbo | size(WIDTH, EQUAL, 40),
    trades | flex,
  });

  // Middle: Depth chart
  auto middle = render_depth_chart(book_, 8, 40) | flex;

  // Bottom: Status bar
  auto bottom = render_status_bar(state_);

  // Full layout
  return vbox({
    top_row,
    middle,
    bottom,
  }) | border;
}

bool TuiDashboard::handle_event(Event event) {
  // Restart on 'r' or 'R'
  if (event == Event::Character('r') || event == Event::Character('R')) {
    state_.request_restart();
    return true;
  }

  // Quit on 'q' or 'Q'
  if (event == Event::Character('q') || event == Event::Character('Q')) {
    state_.request_quit();
    screen_.ExitLoopClosure()();
    return true;
  }

  // Quit on Escape
  if (event == Event::Escape) {
    state_.request_quit();
    screen_.ExitLoopClosure()();
    return true;
  }

  // Pause/resume on Space
  if (event == Event::Character(' ')) {
    state_.toggle_pause();
    return true;
  }

  // Speed up on '+' or '='
  if (event == Event::Character('+') || event == Event::Character('=')) {
    state_.speed_up(2.0);
    return true;
  }

  // Slow down on '-' or '_'
  if (event == Event::Character('-') || event == Event::Character('_')) {
    state_.slow_down(2.0);
    return true;
  }

  // Speed up on arrow right
  if (event == Event::ArrowRight) {
    state_.speed_up(1.5);
    return true;
  }

  // Slow down on arrow left
  if (event == Event::ArrowLeft) {
    state_.slow_down(1.5);
    return true;
  }

  // Custom event triggers refresh (do nothing, just let it re-render)
  if (event == Event::Custom) {
    return true;
  }

  return false;
}
