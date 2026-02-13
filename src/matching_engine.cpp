// src/matching_engine.cpp
#include "matching_engine.hpp"
#include "order_book.hpp"

#include <algorithm>

std::vector<Fill> MatchingEngine::match(Order& aggressor, OrderBook& book) {
  if (!crosses_spread(aggressor, book)) {
    return {};
  }

  if (aggressor.side == Side::BID) {
    return match_bid(aggressor, book);
  } else {
    return match_ask(aggressor, book);
  }
}

bool MatchingEngine::crosses_spread(const Order& order, const OrderBook& book) const {
  if (order.side == Side::BID) {
    // buy order crosses if bid price >= best ask
    auto best_ask = book.best_ask();
    return best_ask.has_value() && order.price >= *best_ask;
  } else {
    // sell order crosses if ask price <= best bid
    auto best_bid = book.best_bid();
    return best_bid.has_value() && order.price <= *best_bid;
  }
}

std::vector<Fill> MatchingEngine::match_bid(Order& aggressor, OrderBook& book) {
  std::vector<Fill> fills;
  auto& asks = book.asks();
  auto& index = book.index();

  // walk ask side in price-time priority (lowest price first, then FIFO)
  while (aggressor.quantity > 0 && !asks.empty()) {
    auto level_it = asks.begin();
    Price level_price = level_it->first;

    // stop if we've exhausted matchable prices
    if (aggressor.price < level_price) {
      break;
    }

    Level& level = level_it->second;

    // match against orders in this level (FIFO order)
    while (aggressor.quantity > 0 && !level.orders.empty()) {
      auto order_it = level.orders.begin();
      Order& passive = *order_it;

      Quantity fill_qty = std::min(aggressor.quantity, passive.quantity);

      // generate fill at passive order's price
      fills.emplace_back(
        aggressor.id,
        passive.id,
        level_price,
        fill_qty,
        aggressor.timestamp
      );

      aggressor.quantity -= fill_qty;

      if (fill_qty >= passive.quantity) {
        // passive order fully filled - remove from book
        index.erase(passive.id);
        level.remove_order(order_it);
      } else {
        // passive order partially filled - reduce quantity
        level.reduce_order(order_it, fill_qty);
      }
    }

    // clean up empty level
    if (level.empty()) {
      asks.erase(level_it);
    }
  }

  return fills;
}

std::vector<Fill> MatchingEngine::match_ask(Order& aggressor, OrderBook& book) {
  std::vector<Fill> fills;
  auto& bids = book.bids();
  auto& index = book.index();

  // walk bid side in price-time priority (highest price first, then FIFO)
  while (aggressor.quantity > 0 && !bids.empty()) {
    auto level_it = bids.begin();
    Price level_price = level_it->first;

    // stop if we've exhausted matchable prices
    if (aggressor.price > level_price) {
      break;
    }

    Level& level = level_it->second;

    // match against orders in this level (FIFO order)
    while (aggressor.quantity > 0 && !level.orders.empty()) {
      auto order_it = level.orders.begin();
      Order& passive = *order_it;

      Quantity fill_qty = std::min(aggressor.quantity, passive.quantity);

      // generate fill at passive order's price
      fills.emplace_back(
        aggressor.id,
        passive.id,
        level_price,
        fill_qty,
        aggressor.timestamp
      );

      aggressor.quantity -= fill_qty;

      if (fill_qty >= passive.quantity) {
        // passive order fully filled - remove from book
        index.erase(passive.id);
        level.remove_order(order_it);
      } else {
        // passive order partially filled - reduce quantity
        level.reduce_order(order_it, fill_qty);
      }
    }

    // clean up empty level
    if (level.empty()) {
      bids.erase(level_it);
    }
  }

  return fills;
}
