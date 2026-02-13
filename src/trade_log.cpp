// src/trade_log.cpp
#include "trade_log.hpp"

#include <algorithm>

TradeLog::TradeLog(size_t max_size)
    : max_size_(max_size)
{}

void TradeLog::record(const Fill& fill) {
  std::lock_guard<std::mutex> lock(mutex_);
  trades_.push_back(fill);
  total_volume_ += fill.quantity;
  total_count_++;

  // evict oldest if over capacity
  while (trades_.size() > max_size_) {
    trades_.pop_front();
  }
}

void TradeLog::record(const std::vector<Fill>& fills) {
  std::lock_guard<std::mutex> lock(mutex_);
  for (const auto& fill : fills) {
    trades_.push_back(fill);
    total_volume_ += fill.quantity;
    total_count_++;
  }

  // evict oldest if over capacity
  while (trades_.size() > max_size_) {
    trades_.pop_front();
  }
}

std::vector<Fill> TradeLog::recent(size_t n) const {
  std::lock_guard<std::mutex> lock(mutex_);
  size_t count = std::min(n, trades_.size());
  std::vector<Fill> result;
  result.reserve(count);

  // get most recent N (from the back)
  auto start = trades_.end() - static_cast<std::ptrdiff_t>(count);
  for (auto it = start; it != trades_.end(); ++it) {
    result.push_back(*it);
  }

  // reverse so newest is first
  std::reverse(result.begin(), result.end());
  return result;
}

std::vector<Fill> TradeLog::all() const {
  std::lock_guard<std::mutex> lock(mutex_);
  return std::vector<Fill>(trades_.begin(), trades_.end());
}

uint64_t TradeLog::total_volume() const {
  std::lock_guard<std::mutex> lock(mutex_);
  return total_volume_;
}

size_t TradeLog::total_count() const {
  std::lock_guard<std::mutex> lock(mutex_);
  return total_count_;
}

void TradeLog::clear() {
  std::lock_guard<std::mutex> lock(mutex_);
  trades_.clear();
  total_volume_ = 0;
  total_count_ = 0;
}
