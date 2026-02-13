// include/trade_log.hpp
#ifndef TRADE_LOG_HPP
#define TRADE_LOG_HPP

#include "matching_engine.hpp"

#include <deque>
#include <mutex>
#include <vector>

/**
 * @brief Thread-safe circular buffer for recent trades.
 *
 * Stores the most recent N trades for display in the TUI.
 * Uses a mutex to allow concurrent recording from the replay
 * thread and reading from the TUI render thread.
 */
class TradeLog {
public:
  static constexpr size_t DEFAULT_MAX_TRADES = 100;

  explicit TradeLog(size_t max_size = DEFAULT_MAX_TRADES);

  /**
   * @brief Record a single trade.
   * Thread-safe.
   */
  void record(const Fill& fill);

  /**
   * @brief Record multiple trades.
   * Thread-safe.
   */
  void record(const std::vector<Fill>& fills);

  /**
   * @brief Get the N most recent trades.
   * Thread-safe. Returns a copy.
   */
  std::vector<Fill> recent(size_t n) const;

  /**
   * @brief Get all stored trades.
   * Thread-safe. Returns a copy.
   */
  std::vector<Fill> all() const;

  /**
   * @brief Get total volume traded.
   */
  uint64_t total_volume() const;

  /**
   * @brief Get total number of trades recorded.
   */
  size_t total_count() const;

  /**
   * @brief Clear all trades.
   */
  void clear();

private:
  std::deque<Fill> trades_;
  size_t max_size_;
  uint64_t total_volume_ = 0;
  size_t total_count_ = 0;
  mutable std::mutex mutex_;
};

#endif // TRADE_LOG_HPP
