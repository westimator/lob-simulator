// include/level.hpp
#ifndef LEVEL_HPP
#define LEVEL_HPP

#include "order.hpp"
#include <list>

/**
 * @brief A price level containing orders in FIFO (time priority) order.
 *
 * Uses std::list for O(1) insertion/removal and stable iterators.
 */
struct Level {
  Quantity total_quantity = 0;  ///< sum of all order quantities at this level
  std::list<Order> orders;      ///< orders in arrival order (front = oldest)

  /**
   * @brief Add an order to the back of the queue.
   * @param order The order to add
   */
  void add_order(const Order& order) {
    orders.push_back(order);
    total_quantity += order.quantity;
  }

  /**
   * @brief Remove an order from the level.
   * @param it Iterator to the order to remove
   */
  void remove_order(std::list<Order>::iterator it) {
    total_quantity -= it->quantity;
    orders.erase(it);
  }

  /**
   * @brief Reduce an order's quantity (partial fill or cancel).
   * @param it Iterator to the order
   * @param delta Amount to reduce by
   */
  void reduce_order(std::list<Order>::iterator it, Quantity delta) {
    it->quantity -= delta;
    total_quantity -= delta;
  }

  /**
   * @brief Check if the level has no orders.
   * @return true if empty
   */
  bool empty() const {
    return orders.empty();
  }
};

/**
 * @brief Reference to an order for O(1) lookup in the index.
 *
 * Stores enough information to locate and remove an order without searching:
 * the side (to pick bids_ or asks_), price (to find the Level), and an
 * iterator directly into the Level's order list.
 */
struct OrderRef {
  Side side;                        ///< which side the order is on
  Price price;                      ///< price level key
  std::list<Order>::iterator it;    ///< iterator into Level::orders

  /**
   * @brief Construct an order reference.
   * @param side_ BID or ASK
   * @param price_ The price level
   * @param it_ Iterator to the order in the level's list
   */
  OrderRef(Side side_, Price price_, std::list<Order>::iterator it_)
      : side(side_), price(price_), it(it_) {}
};

#endif // LEVEL_HPP
