// include/tui/panels.hpp
#ifndef TUI_PANELS_HPP
#define TUI_PANELS_HPP

#include "order_book.hpp"
#include "trade_log.hpp"
#include "replay_state.hpp"

#include <ftxui/dom/elements.hpp>

#include <cstddef>

/**
 * @brief Render the BBO (Best Bid/Offer) panel.
 */
ftxui::Element render_bbo_panel(const OrderBook& book);

/**
 * @brief Render the market depth chart.
 * @param book The order book
 * @param levels Number of price levels to show per side
 * @param bar_width Maximum width of the bar in characters
 */
ftxui::Element render_depth_chart(const OrderBook& book, size_t levels = 8, int bar_width = 30);

/**
 * @brief Render the recent trades panel.
 * @param trade_log The trade log
 * @param max_trades Maximum number of trades to display
 */
ftxui::Element render_trades_panel(const TradeLog& trade_log, size_t max_trades = 10);

/**
 * @brief Render the status bar with progress and controls.
 */
ftxui::Element render_status_bar(const ReplayState& state);

#endif // TUI_PANELS_HPP
