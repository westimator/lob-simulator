// include/tui/tui_dashboard.hpp
#ifndef TUI_DASHBOARD_HPP
#define TUI_DASHBOARD_HPP

#include "order_book.hpp"
#include "trade_log.hpp"
#include "replay_state.hpp"

#include <ftxui/component/component.hpp>
#include <ftxui/component/screen_interactive.hpp>

#include <mutex>

/**
 * @brief Main TUI dashboard controller.
 *
 * Manages the FTXUI screen and event loop. Renders the order book
 * state, trade log, and replay progress. Handles keyboard input
 * for pause/resume, speed control, and quit.
 */
class TuiDashboard {
public:
  /**
   * @brief Construct a TUI dashboard.
   * @param book Reference to the order book (read by TUI thread)
   * @param trades Reference to the trade log (read by TUI thread)
   * @param state Reference to the replay state (read/write by both threads)
   */
  TuiDashboard(const OrderBook& book,
               const TradeLog& trades,
               ReplayState& state);

  /**
   * @brief Run the TUI event loop.
   *
   * This is blocking - returns when the user quits or replay finishes
   * and user presses a key.
   */
  void run();

  /**
   * @brief Request a screen refresh from another thread.
   *
   * Call this after updating the order book or trade log to
   * trigger a re-render.
   */
  void request_refresh();

private:
  /**
   * @brief Render the complete dashboard layout.
   */
  ftxui::Element render();

  /**
   * @brief Handle keyboard events.
   * @return true if event was handled
   */
  bool handle_event(ftxui::Event event);

  const OrderBook& book_;
  const TradeLog& trades_;
  ReplayState& state_;
  ftxui::ScreenInteractive screen_;
  std::mutex render_mutex_;
};

#endif // TUI_DASHBOARD_HPP
