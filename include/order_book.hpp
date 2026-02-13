// include/order_book.hpp
#ifndef ORDER_BOOK_HPP
#define ORDER_BOOK_HPP

#include "types.hpp"
#include "order.hpp"
#include "level.hpp"
#include "matching_engine.hpp"

#include <map>
#include <unordered_map>
#include <optional>
#include <vector>

/**
 * @brief Best bid and offer snapshot.
 */
struct BBO {
  std::optional<Price> bid_price;
  std::optional<Quantity> bid_quantity;
  std::optional<Price> ask_price;
  std::optional<Quantity> ask_quantity;
};

/**
 * @brief Single price level in depth view.
 */
struct DepthLevel {
  Price price;
  Quantity quantity;
  size_t order_count;
};

/**
 * @brief Limit order book with price-time priority.
 *
 * Maintains bid and ask sides with O(1) order lookup via an index.
 * Does not handle crossing/matching logic - that is delegated to MatchingEngine.
 */
class OrderBook {
public:
  OrderBook() = default;

  // order management

  /**
   * @brief Add an order with matching.
   *
   * If the order crosses the spread, it will be matched against resting orders
   * on the opposite side. Any residual quantity rests in the book.
   *
   * @param order The order to add
   * @param engine The matching engine to use
   * @return Vector of fills generated (empty if order rests without matching)
   */
  std::vector<Fill> add_order(const Order& order, MatchingEngine& engine);

  /**
   * @brief Add an order to the book (no crossing check).
   *
   * O(log P) where P is the number of price levels on that side.
   * The order is appended to the back of the level's FIFO queue.
   *
   * @param order The order to add
   * @return true if added, false if order ID already exists
   */
  bool add_order_to_book(const Order& order);

  /**
   * @brief Cancel an order by ID.
   *
   * O(1) lookup via hash index, O(1) removal from std::list.
   * Automatically removes empty price levels.
   *
   * @param id The order ID to cancel
   * @return true if found and cancelled, false if not found
   */
  bool cancel_order(OrderId id);

  /**
   * @brief Modify an order's quantity.
   *
   * If reducing quantity: O(1), keeps time priority;
   * If increasing quantity: O(log P), loses time priority (cancel + re-add);
   * If new_quantity is 0, treated as cancel.
   *
   * @param id The order ID to modify
   * @param new_quantity The new quantity
   * @return true if found and modified, false if not found
   */
  bool modify_order(OrderId id, Quantity new_quantity);


  // market data queries

  /**
   * @brief Get the best bid and offer.
   *
   * O(1) - just reads the first element of each side's map.
   *
   * @return BBO struct with optional prices/quantities (empty if side is empty)
   */
  BBO get_bbo() const;

  /**
   * @brief Get top N price levels for a side.
   *
   * O(levels) iteration through the sorted map.
   *
   * @param side BID or ASK
   * @param levels Maximum number of levels to return
   * @return Vector of DepthLevel structs, best price first
   */
  std::vector<DepthLevel> get_depth(Side side, size_t levels) const;

  /**
   * @brief Calculate volume-weighted average price for a target quantity.
   *
   * Simulates filling target_quantity by walking the book.
   * O(L) where L is the number of levels needed to fill.
   *
   * @param side BID or ASK (the side you'd be taking from)
   * @param target_quantity The quantity to simulate filling
   * @return VWAP if any quantity could be filled, nullopt if book side is empty
   */
  std::optional<double> get_vwap(Side side, Quantity target_quantity) const;


  // accessors for matching engine

  /** @brief Mutable access to bid levels (for matching engine). */
  std::map<Price, Level, std::greater<Price>>& bids() { return bids_; }

  /** @brief Mutable access to ask levels (for matching engine). */
  std::map<Price, Level>& asks() { return asks_; }

  /** @brief Const access to bid levels. */
  const std::map<Price, Level, std::greater<Price>>& bids() const { return bids_; }

  /** @brief Const access to ask levels. */
  const std::map<Price, Level>& asks() const { return asks_; }

  /** @brief Mutable access to order index (for matching engine). */
  std::unordered_map<OrderId, OrderRef>& index() { return index_; }

  /** @brief Const access to order index. */
  const std::unordered_map<OrderId, OrderRef>& index() const { return index_; }


  // utility

  /**
   * @brief Clear all orders from the book (useful for resetting book state)
   */
  void clear();

  /**
   * @brief Check if an order exists in the book.
   * @param id The order ID to check
   * @return true if order exists, false otherwise
   */
  bool has_order(OrderId id) const;

  /**
   * @brief Get the best bid price.
   * @return Best bid price, or nullopt if no bids
   */
  std::optional<Price> best_bid() const;

  /**
   * @brief Get the best ask price.
   * @return Best ask price, or nullopt if no asks
   */
  std::optional<Price> best_ask() const;

  /**
   * @brief Remove a price level if it's empty.
   *
   * Called by matching engine after exhausting a level.
   *
   * @param side BID or ASK
   * @param price The price level to potentially remove
   */
  void remove_empty_level(Side side, Price price);

private:
  /// @brief Bid levels sorted by price descending (highest = best bid first).
  std::map<Price, Level, std::greater<Price>> bids_;

  /// @brief Ask levels sorted by price ascending (lowest = best ask first).
  std::map<Price, Level> asks_;

  /// @brief Hash index for O(1) order lookup by ID. Maps to OrderRef containing
  ///        the side, price, and iterator into the level's order list.
  std::unordered_map<OrderId, OrderRef> index_;
};

#endif // ORDER_BOOK_HPP
