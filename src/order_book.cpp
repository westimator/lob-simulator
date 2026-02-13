// src/order_book.cpp
#include "order_book.hpp"

#include <algorithm>

std::vector<Fill> OrderBook::add_order(const Order& order, MatchingEngine& engine) {
  // reject duplicate order ids
  if (index_.find(order.id) != index_.end()) {
    return {};
  }

  // make a copy that matching can modify
  Order aggressor = order;

  // attempt to match against opposite side
  std::vector<Fill> fills = engine.match(aggressor, *this);

  // if there's residual quantity, rest it in the book
  if (aggressor.quantity > 0) {
    add_order_to_book(aggressor);
  }

  return fills;
}

bool OrderBook::add_order_to_book(const Order& order) {
  // check for duplicate order id
  if (index_.find(order.id) != index_.end()) {
    return false;
  }

  if (order.side == Side::BID) {
    Level& level = bids_[order.price];
    level.add_order(order);
    auto it = std::prev(level.orders.end());
    index_.emplace(order.id, OrderRef(order.side, order.price, it));
  } else {
    Level& level = asks_[order.price];
    level.add_order(order);
    auto it = std::prev(level.orders.end());
    index_.emplace(order.id, OrderRef(order.side, order.price, it));
  }

  return true;
}

bool OrderBook::cancel_order(OrderId id) {
  auto idx_it = index_.find(id);
  if (idx_it == index_.end()) {
    return false;
  }

  OrderRef& ref = idx_it->second;

  if (ref.side == Side::BID) {
    auto level_it = bids_.find(ref.price);
    if (level_it != bids_.end()) {
      level_it->second.remove_order(ref.it);
      if (level_it->second.empty()) {
        bids_.erase(level_it);
      }
    }
  } else {
    auto level_it = asks_.find(ref.price);
    if (level_it != asks_.end()) {
      level_it->second.remove_order(ref.it);
      if (level_it->second.empty()) {
        asks_.erase(level_it);
      }
    }
  }

  index_.erase(idx_it);
  return true;
}

bool OrderBook::modify_order(OrderId id, Quantity new_quantity) {
  auto idx_it = index_.find(id);
  if (idx_it == index_.end()) {
    return false;
  }

  OrderRef& ref = idx_it->second;
  Quantity current_quantity = ref.it->quantity;

  if (new_quantity == 0) {
    // treat as cancel
    return cancel_order(id);
  }

  if (new_quantity < current_quantity) {
    // reduce in place - keeps time priority
    Quantity delta = current_quantity - new_quantity;
    if (ref.side == Side::BID) {
      auto level_it = bids_.find(ref.price);
      if (level_it != bids_.end()) {
        level_it->second.reduce_order(ref.it, delta);
      }
    } else {
      auto level_it = asks_.find(ref.price);
      if (level_it != asks_.end()) {
        level_it->second.reduce_order(ref.it, delta);
      }
    }
  } else if (new_quantity > current_quantity) {
    // increasing quantity loses time priority - cancel and re-add
    Order order = *(ref.it);
    order.quantity = new_quantity;
    cancel_order(id);
    add_order_to_book(order);
  }
  // if equal, no change needed

  return true;
}

BBO OrderBook::get_bbo() const {
  BBO bbo;

  if (!bids_.empty()) {
    const auto& best_bid = bids_.begin();
    bbo.bid_price = best_bid->first;
    bbo.bid_quantity = best_bid->second.total_quantity;
  }

  if (!asks_.empty()) {
    const auto& best_ask = asks_.begin();
    bbo.ask_price = best_ask->first;
    bbo.ask_quantity = best_ask->second.total_quantity;
  }

  return bbo;
}

std::vector<DepthLevel> OrderBook::get_depth(Side side, size_t levels) const {
  std::vector<DepthLevel> depth;
  depth.reserve(levels);

  if (side == Side::BID) {
    size_t count = 0;
    for (const auto& [price, level] : bids_) {
      if (count >= levels) break;
      depth.push_back({price, level.total_quantity, level.orders.size()});
      ++count;
    }
  } else {
    size_t count = 0;
    for (const auto& [price, level] : asks_) {
      if (count >= levels) break;
      depth.push_back({price, level.total_quantity, level.orders.size()});
      ++count;
    }
  }

  return depth;
}

std::optional<double> OrderBook::get_vwap(Side side, Quantity target_quantity) const {
  if (target_quantity == 0) {
    return std::nullopt;
  }

  double total_value = 0.0;
  Quantity remaining = target_quantity;

  if (side == Side::BID) {
    for (const auto& [price, level] : bids_) {
      Quantity take = std::min(remaining, level.total_quantity);
      total_value += static_cast<double>(price) * static_cast<double>(take);
      remaining -= take;
      if (remaining == 0) break;
    }
  } else {
    for (const auto& [price, level] : asks_) {
      Quantity take = std::min(remaining, level.total_quantity);
      total_value += static_cast<double>(price) * static_cast<double>(take);
      remaining -= take;
      if (remaining == 0) break;
    }
  }

  Quantity filled = target_quantity - remaining;
  if (filled == 0) {
    return std::nullopt;
  }

  return total_value / static_cast<double>(filled);
}

void OrderBook::clear() {
  bids_.clear();
  asks_.clear();
  index_.clear();
}

bool OrderBook::has_order(OrderId id) const {
  return index_.find(id) != index_.end();
}

std::optional<Price> OrderBook::best_bid() const {
  if (bids_.empty()) {
    return std::nullopt;
  }
  return bids_.begin()->first;
}

std::optional<Price> OrderBook::best_ask() const {
  if (asks_.empty()) {
    return std::nullopt;
  }
  return asks_.begin()->first;
}

void OrderBook::remove_empty_level(Side side, Price price) {
  if (side == Side::BID) {
    auto it = bids_.find(price);
    if (it != bids_.end() && it->second.empty()) {
      bids_.erase(it);
    }
  } else {
    auto it = asks_.find(price);
    if (it != asks_.end() && it->second.empty()) {
      asks_.erase(it);
    }
  }
}
