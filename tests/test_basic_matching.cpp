// tests/test_basic_matching.cpp
#include "../include/order_book.hpp"
#include "../include/matching_engine.hpp"

#include <iostream>
#include <cassert>

// simple test macros
#define TEST(name) void name()
#define RUN_TEST(name) do { \
  std::cout << "Running " << #name << "... "; \
  name(); \
  std::cout << "PASSED\n"; \
  ++tests_passed; \
} while(0)

#define ASSERT_EQ(a, b) do { \
  if ((a) != (b)) { \
    std::cerr << "\nAssertion failed: " << #a << " == " << #b \
              << " (" << (a) << " != " << (b) << ")\n"; \
    assert(false); \
  } \
} while(0)

#define ASSERT_TRUE(cond) do { \
  if (!(cond)) { \
    std::cerr << "\nAssertion failed: " << #cond << "\n"; \
    assert(false); \
  } \
} while(0)

#define ASSERT_FALSE(cond) ASSERT_TRUE(!(cond))

static int tests_passed = 0;

// test: add order to empty book (should rest)
TEST(test_add_order_to_empty_book) {
  OrderBook book;
  MatchingEngine engine;

  Order bid(1, Side::BID, 10000, 100, 1);
  auto fills = book.add_order(bid, engine);

  ASSERT_TRUE(fills.empty());  // no matching, order should rest
  ASSERT_TRUE(book.has_order(1));
  ASSERT_EQ(book.best_bid().value(), 10000);
  ASSERT_FALSE(book.best_ask().has_value());
}

// test: add non-crossing orders (both should rest)
TEST(test_non_crossing_orders) {
  OrderBook book;
  MatchingEngine engine;

  // add bid at 100
  Order bid(1, Side::BID, 10000, 100, 1);
  auto fills1 = book.add_order(bid, engine);
  ASSERT_TRUE(fills1.empty());

  // add ask at 101 (no cross)
  Order ask(2, Side::ASK, 10100, 50, 2);
  auto fills2 = book.add_order(ask, engine);
  ASSERT_TRUE(fills2.empty());

  ASSERT_TRUE(book.has_order(1));
  ASSERT_TRUE(book.has_order(2));
  ASSERT_EQ(book.best_bid().value(), 10000);
  ASSERT_EQ(book.best_ask().value(), 10100);
}

// test: add crossing order generates fill
TEST(test_crossing_order_generates_fill) {
  OrderBook book;
  MatchingEngine engine;

  // add resting ask at 100
  Order ask(1, Side::ASK, 10000, 100, 1);
  book.add_order(ask, engine);

  // add crossing bid at 100 (should match)
  Order bid(2, Side::BID, 10000, 100, 2);
  auto fills = book.add_order(bid, engine);

  ASSERT_EQ(fills.size(), 1u);
  ASSERT_EQ(fills[0].aggressor_id, 2u);
  ASSERT_EQ(fills[0].passive_id, 1u);
  ASSERT_EQ(fills[0].price, 10000);
  ASSERT_EQ(fills[0].quantity, 100u);

  // both orders should be gone (fully filled)
  ASSERT_FALSE(book.has_order(1));
  ASSERT_FALSE(book.has_order(2));
}

// test: partial fill - aggressor larger than passive
TEST(test_partial_fill_aggressor_larger) {
  OrderBook book;
  MatchingEngine engine;

  // add resting ask for 50 shares
  Order ask(1, Side::ASK, 10000, 50, 1);
  book.add_order(ask, engine);

  // add crossing bid for 100 shares
  Order bid(2, Side::BID, 10000, 100, 2);
  auto fills = book.add_order(bid, engine);

  ASSERT_EQ(fills.size(), 1u);
  ASSERT_EQ(fills[0].quantity, 50u);  // only 50 could fill

  // passive order gone, residual bid rests
  ASSERT_FALSE(book.has_order(1));
  ASSERT_TRUE(book.has_order(2));

  // check residual quantity via BBO
  auto bbo = book.get_bbo();
  ASSERT_EQ(bbo.bid_quantity.value(), 50u);  // 100 - 50 = 50 remaining
}

// test: partial fill - passive larger than aggressor
TEST(test_partial_fill_passive_larger) {
  OrderBook book;
  MatchingEngine engine;

  // add resting ask for 100 shares
  Order ask(1, Side::ASK, 10000, 100, 1);
  book.add_order(ask, engine);

  // add crossing bid for 30 shares
  Order bid(2, Side::BID, 10000, 30, 2);
  auto fills = book.add_order(bid, engine);

  ASSERT_EQ(fills.size(), 1u);
  ASSERT_EQ(fills[0].quantity, 30u);

  // aggressor fully filled, passive still resting with reduced qty
  ASSERT_TRUE(book.has_order(1));
  ASSERT_FALSE(book.has_order(2));

  auto bbo = book.get_bbo();
  ASSERT_EQ(bbo.ask_quantity.value(), 70u);  // 100 - 30 = 70 remaining
}

// test: multiple fills across price levels
TEST(test_multiple_fills_across_levels) {
  OrderBook book;
  MatchingEngine engine;

  // add resting asks at multiple price levels
  Order ask1(1, Side::ASK, 10000, 50, 1);   // best ask: 100
  Order ask2(2, Side::ASK, 10100, 50, 2);   // 101
  Order ask3(3, Side::ASK, 10200, 50, 3);   // 102
  book.add_order(ask1, engine);
  book.add_order(ask2, engine);
  book.add_order(ask3, engine);

  // add aggressive bid that sweeps through levels
  Order bid(4, Side::BID, 10200, 120, 4);  // willing to pay up to 102
  auto fills = book.add_order(bid, engine);

  // should fill 50@100, 50@101, 20@102
  ASSERT_EQ(fills.size(), 3u);

  ASSERT_EQ(fills[0].price, 10000);
  ASSERT_EQ(fills[0].quantity, 50u);
  ASSERT_EQ(fills[1].price, 10100);
  ASSERT_EQ(fills[1].quantity, 50u);
  ASSERT_EQ(fills[2].price, 10200);
  ASSERT_EQ(fills[2].quantity, 20u);

  // ask1 and ask2 fully filled, ask3 partially filled
  ASSERT_FALSE(book.has_order(1));
  ASSERT_FALSE(book.has_order(2));
  ASSERT_TRUE(book.has_order(3));

  auto bbo = book.get_bbo();
  ASSERT_EQ(bbo.ask_price.value(), 10200);
  ASSERT_EQ(bbo.ask_quantity.value(), 30u);  // 50 - 20 = 30
}

// test: time priority at same price level
TEST(test_time_priority_at_same_price) {
  OrderBook book;
  MatchingEngine engine;

  // add multiple asks at the same price (different timestamps)
  Order ask1(1, Side::ASK, 10000, 30, 100);  // first (oldest)
  Order ask2(2, Side::ASK, 10000, 40, 200);  // second
  Order ask3(3, Side::ASK, 10000, 50, 300);  // third (newest)
  book.add_order(ask1, engine);
  book.add_order(ask2, engine);
  book.add_order(ask3, engine);

  // verify total quantity at the level
  auto bbo = book.get_bbo();
  ASSERT_EQ(bbo.ask_quantity.value(), 120u);  // 30 + 40 + 50

  // add bid that partially fills the level
  Order bid(4, Side::BID, 10000, 50, 400);
  auto fills = book.add_order(bid, engine);

  // should fill against ask1 (30) first, then ask2 (20)
  ASSERT_EQ(fills.size(), 2u);
  ASSERT_EQ(fills[0].passive_id, 1u);  // first order filled first
  ASSERT_EQ(fills[0].quantity, 30u);
  ASSERT_EQ(fills[1].passive_id, 2u);  // then second order
  ASSERT_EQ(fills[1].quantity, 20u);

  // ask1 gone, ask2 reduced, ask3 untouched
  ASSERT_FALSE(book.has_order(1));
  ASSERT_TRUE(book.has_order(2));
  ASSERT_TRUE(book.has_order(3));

  // verify remaining quantities
  bbo = book.get_bbo();
  ASSERT_EQ(bbo.ask_quantity.value(), 70u);  // 20 + 50
}

// test: sell order matching against bids
TEST(test_sell_order_matching) {
  OrderBook book;
  MatchingEngine engine;

  // add resting bids
  Order bid1(1, Side::BID, 10200, 30, 1);  // best bid: 102
  Order bid2(2, Side::BID, 10100, 40, 2);  // 101
  book.add_order(bid1, engine);
  book.add_order(bid2, engine);

  // add aggressive sell that hits both levels
  Order ask(3, Side::ASK, 10100, 60, 3);  // willing to sell at 101 or better
  auto fills = book.add_order(ask, engine);

  // should fill 30@102 first (better price for seller), then 30@101
  ASSERT_EQ(fills.size(), 2u);
  ASSERT_EQ(fills[0].price, 10200);  // matches best bid first
  ASSERT_EQ(fills[0].quantity, 30u);
  ASSERT_EQ(fills[1].price, 10100);
  ASSERT_EQ(fills[1].quantity, 30u);

  // bid1 gone, bid2 reduced
  ASSERT_FALSE(book.has_order(1));
  ASSERT_TRUE(book.has_order(2));
}

// test: order with price that doesn't cross fully
TEST(test_price_limit_respected) {
  OrderBook book;
  MatchingEngine engine;

  // add resting asks at different prices
  Order ask1(1, Side::ASK, 10000, 50, 1);  // 100
  Order ask2(2, Side::ASK, 10100, 50, 2);  // 101
  Order ask3(3, Side::ASK, 10200, 50, 3);  // 102
  book.add_order(ask1, engine);
  book.add_order(ask2, engine);
  book.add_order(ask3, engine);

  // add bid that only wants to pay up to 101
  Order bid(4, Side::BID, 10100, 200, 4);
  auto fills = book.add_order(bid, engine);

  // should only fill at 100 and 101, not 102
  ASSERT_EQ(fills.size(), 2u);
  ASSERT_EQ(fills[0].price, 10000);
  ASSERT_EQ(fills[1].price, 10100);

  // ask3 should remain untouched
  ASSERT_TRUE(book.has_order(3));

  // residual bid should rest at 101
  ASSERT_TRUE(book.has_order(4));
  auto bbo = book.get_bbo();
  ASSERT_EQ(bbo.bid_price.value(), 10100);
  ASSERT_EQ(bbo.bid_quantity.value(), 100u);  // 200 - 50 - 50 = 100
}

// test: duplicate order ID rejected
TEST(test_duplicate_order_id_rejected) {
  OrderBook book;
  MatchingEngine engine;

  Order order1(1, Side::BID, 10000, 100, 1);
  auto fills1 = book.add_order(order1, engine);
  ASSERT_TRUE(fills1.empty());
  ASSERT_TRUE(book.has_order(1));

  // try to add another order with same ID
  Order order2(1, Side::ASK, 10100, 50, 2);
  auto fills2 = book.add_order(order2, engine);
  ASSERT_TRUE(fills2.empty());  // rejected, no fills

  // original order should still be there unchanged
  auto bbo = book.get_bbo();
  ASSERT_EQ(bbo.bid_price.value(), 10000);
  ASSERT_EQ(bbo.bid_quantity.value(), 100u);
}

// test: cancel order
TEST(test_cancel_order) {
  OrderBook book;
  MatchingEngine engine;

  Order order(1, Side::BID, 10000, 100, 1);
  book.add_order(order, engine);
  ASSERT_TRUE(book.has_order(1));

  bool cancelled = book.cancel_order(1);
  ASSERT_TRUE(cancelled);
  ASSERT_FALSE(book.has_order(1));
  ASSERT_FALSE(book.best_bid().has_value());
}

// test: cancel nonexistent order
TEST(test_cancel_nonexistent_order) {
  OrderBook book;

  bool cancelled = book.cancel_order(999);
  ASSERT_FALSE(cancelled);
}

// test: modify order reduce quantity (keeps time priority)
TEST(test_modify_reduce_quantity) {
  OrderBook book;
  MatchingEngine engine;

  Order order(1, Side::BID, 10000, 100, 1);
  book.add_order(order, engine);

  bool modified = book.modify_order(1, 50);
  ASSERT_TRUE(modified);
  ASSERT_TRUE(book.has_order(1));

  auto bbo = book.get_bbo();
  ASSERT_EQ(bbo.bid_quantity.value(), 50u);
}

// test: modify order to zero is treated as cancel
TEST(test_modify_to_zero_cancels) {
  OrderBook book;
  MatchingEngine engine;

  Order order(1, Side::BID, 10000, 100, 1);
  book.add_order(order, engine);

  bool modified = book.modify_order(1, 0);
  ASSERT_TRUE(modified);
  ASSERT_FALSE(book.has_order(1));
}

int main() {
  std::cout << "=== Basic matching tests ===\n\n";

  RUN_TEST(test_add_order_to_empty_book);
  RUN_TEST(test_non_crossing_orders);
  RUN_TEST(test_crossing_order_generates_fill);
  RUN_TEST(test_partial_fill_aggressor_larger);
  RUN_TEST(test_partial_fill_passive_larger);
  RUN_TEST(test_multiple_fills_across_levels);
  RUN_TEST(test_time_priority_at_same_price);
  RUN_TEST(test_sell_order_matching);
  RUN_TEST(test_price_limit_respected);
  RUN_TEST(test_duplicate_order_id_rejected);
  RUN_TEST(test_cancel_order);
  RUN_TEST(test_cancel_nonexistent_order);
  RUN_TEST(test_modify_reduce_quantity);
  RUN_TEST(test_modify_to_zero_cancels);

  std::cout << "\n" << tests_passed << " tests passed.\n";
  return 0;
}
