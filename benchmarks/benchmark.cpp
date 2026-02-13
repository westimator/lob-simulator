// benchmarks/benchmark.cpp
// Simple performance benchmark for the order book
//
// Measures:
// - Order insertion throughput (orders/sec)
// - Order cancellation throughput (orders/sec)
// - Matching throughput (orders/sec with fills)

#include "../include/order_book.hpp"
#include "../include/matching_engine.hpp"

#include <algorithm>
#include <chrono>
#include <iomanip>
#include <iostream>
#include <random>
#include <vector>

using Clock = std::chrono::high_resolution_clock;
using Duration = std::chrono::duration<double>;

// Benchmark configuration
constexpr size_t NUM_ORDERS = 1'000'000;
constexpr size_t NUM_PRICE_LEVELS = 100;
constexpr Price BASE_BID_PRICE = 1'000'000;  // $100.00
constexpr Price BASE_ASK_PRICE = 1'001'000;  // $100.10
constexpr Price TICK_SIZE = 100;             // $0.01

struct BenchmarkResult {
  std::string name;
  size_t operations;
  double elapsed_seconds;

  double ops_per_second() const {
    return operations / elapsed_seconds;
  }
};

void print_result(const BenchmarkResult& r) {
  std::cout << std::left << std::setw(30) << r.name
            << std::right << std::setw(12) << r.operations << " ops  "
            << std::fixed << std::setprecision(3) << std::setw(8) << r.elapsed_seconds << " sec  "
            << std::setprecision(0) << std::setw(12) << r.ops_per_second() << " ops/sec\n";
}

// Benchmark 1: Insert orders (no matching, build the book)
BenchmarkResult benchmark_insert_no_match() {
  OrderBook book;
  MatchingEngine engine;

  // Pre-generate orders: alternating bids below spread and asks above spread
  std::vector<Order> orders;
  orders.reserve(NUM_ORDERS);

  for (size_t i = 0; i < NUM_ORDERS; ++i) {
    OrderId id = i + 1;
    Price price;
    Side side;

    if (i % 2 == 0) {
      // Bid: spread across price levels below the spread
      side = Side::BID;
      price = BASE_BID_PRICE - (i % NUM_PRICE_LEVELS) * TICK_SIZE;
    } else {
      // Ask: spread across price levels above the spread
      side = Side::ASK;
      price = BASE_ASK_PRICE + (i % NUM_PRICE_LEVELS) * TICK_SIZE;
    }

    orders.emplace_back(id, side, price, 100, i);
  }

  auto start = Clock::now();

  for (const auto& order : orders) {
    book.add_order(order, engine);
  }

  auto end = Clock::now();
  Duration elapsed = end - start;

  return {"Insert (no matching)", NUM_ORDERS, elapsed.count()};
}

// Benchmark 2: Cancel orders
BenchmarkResult benchmark_cancel() {
  OrderBook book;

  // First, build a book
  for (size_t i = 0; i < NUM_ORDERS; ++i) {
    OrderId id = i + 1;
    Side side = (i % 2 == 0) ? Side::BID : Side::ASK;
    Price price = (side == Side::BID)
                  ? BASE_BID_PRICE - (i % NUM_PRICE_LEVELS) * TICK_SIZE
                  : BASE_ASK_PRICE + (i % NUM_PRICE_LEVELS) * TICK_SIZE;
    book.add_order_to_book(Order(id, side, price, 100, i));
  }

  // Prepare random order of cancellations
  std::vector<OrderId> cancel_order;
  cancel_order.reserve(NUM_ORDERS);
  for (size_t i = 0; i < NUM_ORDERS; ++i) {
    cancel_order.push_back(i + 1);
  }

  // Shuffle for realistic access pattern
  std::mt19937 rng(42);
  std::shuffle(cancel_order.begin(), cancel_order.end(), rng);

  auto start = Clock::now();

  for (OrderId id : cancel_order) {
    book.cancel_order(id);
  }

  auto end = Clock::now();
  Duration elapsed = end - start;

  return {"Cancel (random order)", NUM_ORDERS, elapsed.count()};
}

// Benchmark 3: Aggressive orders that match
BenchmarkResult benchmark_matching() {
  OrderBook book;
  MatchingEngine engine;

  // Build initial book with resting orders
  // Put many small orders on each side so aggressive orders can match
  constexpr size_t BOOK_ORDERS = NUM_ORDERS / 2;

  for (size_t i = 0; i < BOOK_ORDERS; ++i) {
    OrderId id = i + 1;
    Side side = (i % 2 == 0) ? Side::BID : Side::ASK;
    // Prices clustered around the midpoint to ensure matching
    Price price = (side == Side::BID)
                  ? BASE_BID_PRICE + 500 - (i % 10) * TICK_SIZE   // bids: 100.05 down to 99.96
                  : BASE_ASK_PRICE - 500 + (i % 10) * TICK_SIZE;  // asks: 100.05 up to 100.14
    book.add_order_to_book(Order(id, side, price, 10, i));
  }

  // Generate aggressive orders that will cross and match
  std::vector<Order> aggressive_orders;
  aggressive_orders.reserve(BOOK_ORDERS);

  for (size_t i = 0; i < BOOK_ORDERS; ++i) {
    OrderId id = BOOK_ORDERS + i + 1;
    Side side = (i % 2 == 0) ? Side::BID : Side::ASK;
    // Price that crosses the spread
    Price price = (side == Side::BID) ? BASE_ASK_PRICE + 1000 : BASE_BID_PRICE - 1000;
    aggressive_orders.emplace_back(id, side, price, 5, BOOK_ORDERS + i);
  }

  size_t total_fills = 0;

  auto start = Clock::now();

  for (const auto& order : aggressive_orders) {
    auto fills = book.add_order(order, engine);
    total_fills += fills.size();
  }

  auto end = Clock::now();
  Duration elapsed = end - start;

  std::cout << "  (generated " << total_fills << " fills)\n";

  return {"Matching (aggressive)", BOOK_ORDERS, elapsed.count()};
}

// Benchmark 4: Mixed workload (realistic)
BenchmarkResult benchmark_mixed_workload() {
  OrderBook book;
  MatchingEngine engine;
  std::mt19937 rng(123);

  // Simulate a realistic mix:
  // - 60% new orders (some matching, some resting)
  // - 30% cancels
  // - 10% modifications

  constexpr size_t TOTAL_OPS = NUM_ORDERS;
  size_t next_order_id = 1;
  std::vector<OrderId> active_orders;
  active_orders.reserve(TOTAL_OPS);

  std::uniform_int_distribution<int> op_dist(1, 100);
  std::uniform_int_distribution<Price> price_dist(-50, 50);
  std::uniform_int_distribution<Quantity> qty_dist(10, 1000);

  Price mid_price = (BASE_BID_PRICE + BASE_ASK_PRICE) / 2;

  auto start = Clock::now();

  for (size_t i = 0; i < TOTAL_OPS; ++i) {
    int op = op_dist(rng);

    if (op <= 60 || active_orders.empty()) {
      // New order
      Side side = (rng() % 2 == 0) ? Side::BID : Side::ASK;
      Price offset = price_dist(rng) * TICK_SIZE;
      Price price = mid_price + offset;
      Quantity qty = qty_dist(rng);

      Order order(next_order_id, side, price, qty, i);
      auto fills = book.add_order(order, engine);

      if (fills.empty() || order.quantity > 0) {
        // Order rested (fully or partially)
        active_orders.push_back(next_order_id);
      }
      next_order_id++;

    } else if (op <= 90) {
      // Cancel
      if (!active_orders.empty()) {
        std::uniform_int_distribution<size_t> idx_dist(0, active_orders.size() - 1);
        size_t idx = idx_dist(rng);
        OrderId id = active_orders[idx];

        if (book.cancel_order(id)) {
          active_orders[idx] = active_orders.back();
          active_orders.pop_back();
        }
      }

    } else {
      // Modify (reduce quantity)
      if (!active_orders.empty()) {
        std::uniform_int_distribution<size_t> idx_dist(0, active_orders.size() - 1);
        size_t idx = idx_dist(rng);
        OrderId id = active_orders[idx];

        std::uniform_int_distribution<Quantity> new_qty_dist(1, 100);
        book.modify_order(id, new_qty_dist(rng));
      }
    }
  }

  auto end = Clock::now();
  Duration elapsed = end - start;

  return {"Mixed workload (60/30/10)", TOTAL_OPS, elapsed.count()};
}

int main() {
  std::cout << "=== Order Book Benchmark ===\n\n";
  std::cout << "Configuration: " << NUM_ORDERS << " operations per test\n\n";

  std::cout << std::string(70, '-') << "\n";
  std::cout << std::left << std::setw(30) << "Benchmark"
            << std::right << std::setw(12) << "Operations"
            << std::setw(12) << "Time"
            << std::setw(16) << "Throughput\n";
  std::cout << std::string(70, '-') << "\n";

  print_result(benchmark_insert_no_match());
  print_result(benchmark_cancel());
  print_result(benchmark_matching());
  print_result(benchmark_mixed_workload());

  std::cout << std::string(70, '-') << "\n";

  return 0;
}
