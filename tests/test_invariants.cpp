// tests/test_invariants.cpp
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

// helper: check that no empty levels exist in the book
bool check_no_empty_levels(const OrderBook& book) {
  for (const auto& [price, level] : book.bids()) {
    if (level.orders.empty()) {
      std::cerr << "Empty bid level found at price " << price << "\n";
      return false;
    }
  }
  for (const auto& [price, level] : book.asks()) {
    if (level.orders.empty()) {
      std::cerr << "Empty ask level found at price " << price << "\n";
      return false;
    }
  }
  return true;
}

// helper: check that total_quantity matches sum of order quantities
bool check_level_quantities(const OrderBook& book) {
  for (const auto& [price, level] : book.bids()) {
    Quantity sum = 0;
    for (const auto& order : level.orders) {
      sum += order.quantity;
    }
    if (level.total_quantity != sum) {
      std::cerr << "Bid level quantity mismatch at price " << price
                << ": total=" << level.total_quantity << " sum=" << sum << "\n";
      return false;
    }
  }
  for (const auto& [price, level] : book.asks()) {
    Quantity sum = 0;
    for (const auto& order : level.orders) {
      sum += order.quantity;
    }
    if (level.total_quantity != sum) {
      std::cerr << "Ask level quantity mismatch at price " << price
                << ": total=" << level.total_quantity << " sum=" << sum << "\n";
      return false;
    }
  }
  return true;
}

// helper: check all orders in levels exist in index
bool check_orders_in_index(const OrderBook& book) {
  for (const auto& [price, level] : book.bids()) {
    for (const auto& order : level.orders) {
      if (book.index().find(order.id) == book.index().end()) {
        std::cerr << "Bid order " << order.id << " not in index\n";
        return false;
      }
    }
  }
  for (const auto& [price, level] : book.asks()) {
    for (const auto& order : level.orders) {
      if (book.index().find(order.id) == book.index().end()) {
        std::cerr << "Ask order " << order.id << " not in index\n";
        return false;
      }
    }
  }
  return true;
}

// helper: check all index entries point to valid orders
bool check_index_references(const OrderBook& book) {
  for (const auto& [order_id, ref] : book.index()) {
    // check that the iterator is valid by comparing order ID
    if (ref.it->id != order_id) {
      std::cerr << "Index entry " << order_id << " points to order with id "
                << ref.it->id << "\n";
      return false;
    }
    // check that the side and price match
    if (ref.it->side != ref.side) {
      std::cerr << "Index entry " << order_id << " has side mismatch\n";
      return false;
    }
    if (ref.it->price != ref.price) {
      std::cerr << "Index entry " << order_id << " has price mismatch\n";
      return false;
    }
  }
  return true;
}

// helper: check book is not crossed (best bid < best ask)
bool check_not_crossed(const OrderBook& book) {
  auto best_bid = book.best_bid();
  auto best_ask = book.best_ask();

  if (best_bid.has_value() && best_ask.has_value()) {
    if (*best_bid >= *best_ask) {
      std::cerr << "Book is crossed: best_bid=" << *best_bid
                << " best_ask=" << *best_ask << "\n";
      return false;
    }
  }
  return true;
}

// helper: run all invariant checks
bool check_all_invariants(const OrderBook& book) {
  return check_no_empty_levels(book) &&
         check_level_quantities(book) &&
         check_orders_in_index(book) &&
         check_index_references(book) &&
         check_not_crossed(book);
}

// test: invariants hold for empty book
TEST(test_empty_book_invariants) {
  OrderBook book;
  ASSERT_TRUE(check_all_invariants(book));
}

// test: invariants hold after adding orders
TEST(test_invariants_after_adds) {
  OrderBook book;
  MatchingEngine engine;

  // add several bids and asks at different prices
  book.add_order(Order(1, Side::BID, 9900, 100, 1), engine);
  book.add_order(Order(2, Side::BID, 9800, 200, 2), engine);
  book.add_order(Order(3, Side::BID, 9900, 50, 3), engine);  // same price as 1
  book.add_order(Order(4, Side::ASK, 10100, 75, 4), engine);
  book.add_order(Order(5, Side::ASK, 10200, 150, 5), engine);
  book.add_order(Order(6, Side::ASK, 10100, 25, 6), engine);  // same price as 4

  ASSERT_TRUE(check_all_invariants(book));
}

// test: invariants hold after cancels
TEST(test_invariants_after_cancels) {
  OrderBook book;
  MatchingEngine engine;

  // add orders
  book.add_order(Order(1, Side::BID, 9900, 100, 1), engine);
  book.add_order(Order(2, Side::BID, 9900, 200, 2), engine);  // same level
  book.add_order(Order(3, Side::ASK, 10100, 75, 3), engine);

  // cancel one order from a multi-order level
  book.cancel_order(1);
  ASSERT_TRUE(check_all_invariants(book));

  // cancel remaining order from that level (level should be removed)
  book.cancel_order(2);
  ASSERT_TRUE(check_all_invariants(book));

  // cancel the ask
  book.cancel_order(3);
  ASSERT_TRUE(check_all_invariants(book));
}

// test: invariants hold after modifications
TEST(test_invariants_after_modifications) {
  OrderBook book;
  MatchingEngine engine;

  book.add_order(Order(1, Side::BID, 9900, 100, 1), engine);
  book.add_order(Order(2, Side::BID, 9900, 100, 2), engine);

  // reduce quantity
  book.modify_order(1, 50);
  ASSERT_TRUE(check_all_invariants(book));

  // increase quantity (causes re-add with lost time priority)
  book.modify_order(1, 150);
  ASSERT_TRUE(check_all_invariants(book));

  // modify to zero (cancel)
  book.modify_order(2, 0);
  ASSERT_TRUE(check_all_invariants(book));
}

// test: invariants hold after matching
TEST(test_invariants_after_matching) {
  OrderBook book;
  MatchingEngine engine;

  // set up the book
  book.add_order(Order(1, Side::ASK, 10000, 50, 1), engine);
  book.add_order(Order(2, Side::ASK, 10000, 50, 2), engine);
  book.add_order(Order(3, Side::ASK, 10100, 100, 3), engine);
  book.add_order(Order(4, Side::BID, 9900, 75, 4), engine);

  ASSERT_TRUE(check_all_invariants(book));

  // partial fill - aggressor takes some from first level
  book.add_order(Order(5, Side::BID, 10000, 30, 5), engine);
  ASSERT_TRUE(check_all_invariants(book));

  // full fill of first order, partial of second
  book.add_order(Order(6, Side::BID, 10000, 40, 6), engine);
  ASSERT_TRUE(check_all_invariants(book));

  // sweep through levels
  book.add_order(Order(7, Side::BID, 10100, 200, 7), engine);
  ASSERT_TRUE(check_all_invariants(book));
}

// test: no empty levels after full cancel
TEST(test_no_empty_levels_after_cancel) {
  OrderBook book;
  MatchingEngine engine;

  // add single order, then cancel it
  book.add_order(Order(1, Side::BID, 10000, 100, 1), engine);
  book.cancel_order(1);

  ASSERT_TRUE(book.bids().empty());
  ASSERT_TRUE(check_no_empty_levels(book));
}

// test: no empty levels after full match
TEST(test_no_empty_levels_after_match) {
  OrderBook book;
  MatchingEngine engine;

  // add ask, then fully match it
  book.add_order(Order(1, Side::ASK, 10000, 100, 1), engine);
  book.add_order(Order(2, Side::BID, 10000, 100, 2), engine);

  ASSERT_TRUE(book.asks().empty());
  ASSERT_TRUE(check_no_empty_levels(book));
}

// test: level total_quantity correct after partial fill
TEST(test_level_quantity_after_partial_fill) {
  OrderBook book;
  MatchingEngine engine;

  book.add_order(Order(1, Side::ASK, 10000, 100, 1), engine);
  book.add_order(Order(2, Side::ASK, 10000, 100, 2), engine);

  // total should be 200
  auto bbo = book.get_bbo();
  ASSERT_EQ(bbo.ask_quantity.value(), 200u);
  ASSERT_TRUE(check_level_quantities(book));

  // partial fill takes 50
  book.add_order(Order(3, Side::BID, 10000, 50, 3), engine);

  bbo = book.get_bbo();
  ASSERT_EQ(bbo.ask_quantity.value(), 150u);  // 200 - 50
  ASSERT_TRUE(check_level_quantities(book));
}

// test: book never crossed after aggressive orders
TEST(test_book_never_crossed) {
  OrderBook book;
  MatchingEngine engine;

  // set up initial book with spread
  book.add_order(Order(1, Side::BID, 9900, 100, 1), engine);
  book.add_order(Order(2, Side::ASK, 10100, 100, 2), engine);

  // add aggressive buy that should match
  book.add_order(Order(3, Side::BID, 10100, 50, 3), engine);
  ASSERT_TRUE(check_not_crossed(book));

  // add aggressive sell that should match
  book.add_order(Order(4, Side::BID, 10000, 100, 4), engine);  // refresh bid
  book.add_order(Order(5, Side::ASK, 10000, 50, 5), engine);
  ASSERT_TRUE(check_not_crossed(book));

  // aggressive order that sweeps the book
  book.add_order(Order(6, Side::ASK, 10200, 100, 6), engine);  // add ask
  book.add_order(Order(7, Side::BID, 10300, 1000, 7), engine);  // sweep everything
  ASSERT_TRUE(check_not_crossed(book));
}

// test: index consistency after complex operations
TEST(test_index_consistency_complex) {
  OrderBook book;
  MatchingEngine engine;

  // build up a book
  for (OrderId i = 1; i <= 10; ++i) {
    Price price = 9900 + (i % 3) * 100;  // prices 9900, 10000, 10100
    book.add_order(Order(i, Side::BID, price, 100, i), engine);
  }
  for (OrderId i = 11; i <= 20; ++i) {
    Price price = 10200 + (i % 3) * 100;  // prices 10200, 10300, 10400
    book.add_order(Order(i, Side::ASK, price, 100, i), engine);
  }

  ASSERT_TRUE(check_all_invariants(book));
  ASSERT_EQ(book.index().size(), 20u);

  // cancel some orders
  book.cancel_order(5);
  book.cancel_order(15);
  ASSERT_TRUE(check_all_invariants(book));
  ASSERT_EQ(book.index().size(), 18u);

  // modify some orders
  book.modify_order(3, 50);
  book.modify_order(13, 200);
  ASSERT_TRUE(check_all_invariants(book));

  // add crossing order that matches several
  book.add_order(Order(21, Side::BID, 10300, 500, 21), engine);
  ASSERT_TRUE(check_all_invariants(book));
}

// test: order counts match between index and levels
TEST(test_order_count_consistency) {
  OrderBook book;
  MatchingEngine engine;

  book.add_order(Order(1, Side::BID, 10000, 100, 1), engine);
  book.add_order(Order(2, Side::BID, 10000, 100, 2), engine);
  book.add_order(Order(3, Side::BID, 9900, 100, 3), engine);
  book.add_order(Order(4, Side::ASK, 10100, 100, 4), engine);

  // count orders in levels
  size_t level_count = 0;
  for (const auto& [price, level] : book.bids()) {
    level_count += level.orders.size();
  }
  for (const auto& [price, level] : book.asks()) {
    level_count += level.orders.size();
  }

  ASSERT_EQ(level_count, book.index().size());
}

int main() {
  std::cout << "=== Invariant Tests ===\n\n";

  RUN_TEST(test_empty_book_invariants);
  RUN_TEST(test_invariants_after_adds);
  RUN_TEST(test_invariants_after_cancels);
  RUN_TEST(test_invariants_after_modifications);
  RUN_TEST(test_invariants_after_matching);
  RUN_TEST(test_no_empty_levels_after_cancel);
  RUN_TEST(test_no_empty_levels_after_match);
  RUN_TEST(test_level_quantity_after_partial_fill);
  RUN_TEST(test_book_never_crossed);
  RUN_TEST(test_index_consistency_complex);
  RUN_TEST(test_order_count_consistency);

  std::cout << "\n" << tests_passed << " tests passed.\n";
  return 0;
}
