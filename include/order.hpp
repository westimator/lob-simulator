// include/order.hpp
#ifndef ORDER_HPP
#define ORDER_HPP

#include "types.hpp"

/**
 * @brief A single order in the book.
 *
 * Orders are immutable once placed, except for quantity which may be
 * reduced (partial cancel) or the order may be fully cancelled.
 */
struct Order {
  OrderId id;         ///< unique order identifier
  Side side;          ///< BID or ASK
  Price price;        ///< limit price in integer ticks
  Quantity quantity;  ///< remaining quantity (may decrease on partial fills)
  Timestamp timestamp;///< arrival time for time priority

  /**
   * @brief Construct an order.
   * @param id_ Unique order ID
   * @param side_ BID or ASK
   * @param price_ Limit price
   * @param quantity_ Initial quantity
   * @param timestamp_ Arrival timestamp
   */
  Order(OrderId id_, Side side_, Price price_, Quantity quantity_, Timestamp timestamp_)
      : id(id_)
      , side(side_)
      , price(price_)
      , quantity(quantity_)
      , timestamp(timestamp_)
  {}
};

#endif // ORDER_HPP
