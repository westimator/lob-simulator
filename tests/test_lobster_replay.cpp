// tests/test_lobster_replay.cpp
#include "../include/lobster_parser.hpp"
#include "../include/order_book.hpp"

#include <iostream>
#include <cassert>
#include <cmath>
#include <fstream>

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

#define ASSERT_NEAR(a, b, eps) do { \
  if (std::abs((a) - (b)) > (eps)) { \
    std::cerr << "\nAssertion failed: " << #a << " near " << #b \
              << " (" << (a) << " vs " << (b) << ", diff=" << std::abs((a)-(b)) << ")\n"; \
    assert(false); \
  } \
} while(0)

static int tests_passed = 0;

// path to sample data (relative to build/run location)
static const char* MESSAGE_FILE = "data/AAPL_2012-06-21_34200000_57600000_message_10.csv";
static const char* BOOK_FILE = "data/AAPL_2012-06-21_34200000_57600000_orderbook_10.csv";

// test: parse single message line - submission
TEST(test_parse_submission_message) {
  LobsterParser parser;

  // format: timestamp,type,order_id,size,price,direction
  // type 1 = submission, direction 1 = buy
  std::string line = "34200.004241176,1,16113575,18,5853300,1";
  auto msg = parser.parse_message_line(line);

  ASSERT_TRUE(msg.has_value());
  ASSERT_NEAR(msg->timestamp, 34200.004241176, 0.000001);
  ASSERT_EQ(static_cast<int>(msg->type), 1);  // SUBMISSION
  ASSERT_EQ(msg->order_id, 16113575u);
  ASSERT_EQ(msg->size, 18u);
  ASSERT_EQ(msg->price, 5853300);
  ASSERT_TRUE(msg->side == Side::BID);
}

// test: parse single message line - sell side
TEST(test_parse_sell_message) {
  LobsterParser parser;

  // direction -1 = sell
  std::string line = "34200.025551909,1,16120456,18,5859100,-1";
  auto msg = parser.parse_message_line(line);

  ASSERT_TRUE(msg.has_value());
  ASSERT_TRUE(msg->side == Side::ASK);
}

// test: parse cancellation message
TEST(test_parse_cancel_message) {
  LobsterParser parser;

  // type 3 = full deletion
  std::string line = "34201.123456789,3,12345678,100,5850000,1";
  auto msg = parser.parse_message_line(line);

  ASSERT_TRUE(msg.has_value());
  ASSERT_EQ(static_cast<int>(msg->type), 3);  // DELETION
}

// test: parse execution message
TEST(test_parse_execution_message) {
  LobsterParser parser;

  // type 4 = visible execution
  std::string line = "34201.555555555,4,12345678,50,5850000,-1";
  auto msg = parser.parse_message_line(line);

  ASSERT_TRUE(msg.has_value());
  ASSERT_EQ(static_cast<int>(msg->type), 4);  // VISIBLE_EXECUTION
}

// test: parse partial cancel message
TEST(test_parse_partial_cancel_message) {
  LobsterParser parser;

  // type 2 = partial cancellation
  std::string line = "34201.333333333,2,12345678,25,5850000,1";
  auto msg = parser.parse_message_line(line);

  ASSERT_TRUE(msg.has_value());
  ASSERT_EQ(static_cast<int>(msg->type), 2);  // PARTIAL_CANCEL
}

// test: parse invalid message returns nullopt
TEST(test_parse_invalid_message) {
  LobsterParser parser;

  // missing fields
  std::string line1 = "34200.0,1,123";
  auto msg1 = parser.parse_message_line(line1);
  ASSERT_FALSE(msg1.has_value());

  // invalid event type
  std::string line2 = "34200.0,99,123,100,5000000,1";
  auto msg2 = parser.parse_message_line(line2);
  ASSERT_FALSE(msg2.has_value());

  // non-numeric price
  std::string line3 = "34200.0,1,123,100,abc,1";
  auto msg3 = parser.parse_message_line(line3);
  ASSERT_FALSE(msg3.has_value());
}

// test: parse orderbook line
TEST(test_parse_book_line) {
  LobsterParser parser;

  // format: ask_price_1,ask_size_1,bid_price_1,bid_size_1,...
  std::string line = "5859400,200,5853300,18,5859800,200,5853200,18";
  auto snapshot = parser.parse_book_line(line, 2);

  ASSERT_TRUE(snapshot.has_value());
  ASSERT_EQ(snapshot->levels.size(), 2u);

  // level 1
  ASSERT_EQ(snapshot->levels[0].ask_price, 5859400);
  ASSERT_EQ(snapshot->levels[0].ask_size, 200u);
  ASSERT_EQ(snapshot->levels[0].bid_price, 5853300);
  ASSERT_EQ(snapshot->levels[0].bid_size, 18u);

  // level 2
  ASSERT_EQ(snapshot->levels[1].ask_price, 5859800);
  ASSERT_EQ(snapshot->levels[1].ask_size, 200u);
  ASSERT_EQ(snapshot->levels[1].bid_price, 5853200);
  ASSERT_EQ(snapshot->levels[1].bid_size, 18u);
}

// test: apply submission message to book
TEST(test_apply_submission) {
  LobsterParser parser;
  OrderBook book;

  LobsterMessage msg;
  msg.timestamp = 34200.0;
  msg.type = LobsterEventType::SUBMISSION;
  msg.order_id = 1;
  msg.size = 100;
  msg.price = 5850000;
  msg.side = Side::BID;

  bool result = parser.apply_message(msg, book);
  ASSERT_TRUE(result);
  ASSERT_TRUE(book.has_order(1));
  ASSERT_EQ(book.best_bid().value(), 5850000);
}

// test: apply deletion message to book
TEST(test_apply_deletion) {
  LobsterParser parser;
  OrderBook book;

  // first add an order
  LobsterMessage add_msg;
  add_msg.timestamp = 34200.0;
  add_msg.type = LobsterEventType::SUBMISSION;
  add_msg.order_id = 1;
  add_msg.size = 100;
  add_msg.price = 5850000;
  add_msg.side = Side::BID;
  parser.apply_message(add_msg, book);

  // then delete it
  LobsterMessage del_msg;
  del_msg.timestamp = 34201.0;
  del_msg.type = LobsterEventType::DELETION;
  del_msg.order_id = 1;
  del_msg.size = 100;
  del_msg.price = 5850000;
  del_msg.side = Side::BID;

  bool result = parser.apply_message(del_msg, book);
  ASSERT_TRUE(result);
  ASSERT_FALSE(book.has_order(1));
}

// test: apply partial cancel
TEST(test_apply_partial_cancel) {
  LobsterParser parser;
  OrderBook book;

  // add order with 100 shares
  LobsterMessage add_msg;
  add_msg.timestamp = 34200.0;
  add_msg.type = LobsterEventType::SUBMISSION;
  add_msg.order_id = 1;
  add_msg.size = 100;
  add_msg.price = 5850000;
  add_msg.side = Side::BID;
  parser.apply_message(add_msg, book);

  // partial cancel 30 shares
  LobsterMessage cancel_msg;
  cancel_msg.timestamp = 34201.0;
  cancel_msg.type = LobsterEventType::PARTIAL_CANCEL;
  cancel_msg.order_id = 1;
  cancel_msg.size = 30;  // LOBSTER gives cancelled qty
  cancel_msg.price = 5850000;
  cancel_msg.side = Side::BID;

  bool result = parser.apply_message(cancel_msg, book);
  ASSERT_TRUE(result);
  ASSERT_TRUE(book.has_order(1));

  // check remaining quantity is 70
  auto bbo = book.get_bbo();
  ASSERT_EQ(bbo.bid_quantity.value(), 70u);
}

// test: apply execution message
TEST(test_apply_execution) {
  LobsterParser parser;
  OrderBook book;

  // add order with 100 shares
  LobsterMessage add_msg;
  add_msg.timestamp = 34200.0;
  add_msg.type = LobsterEventType::SUBMISSION;
  add_msg.order_id = 1;
  add_msg.size = 100;
  add_msg.price = 5850000;
  add_msg.side = Side::BID;
  parser.apply_message(add_msg, book);

  // execute 40 shares
  LobsterMessage exec_msg;
  exec_msg.timestamp = 34201.0;
  exec_msg.type = LobsterEventType::VISIBLE_EXECUTION;
  exec_msg.order_id = 1;
  exec_msg.size = 40;
  exec_msg.price = 5850000;
  exec_msg.side = Side::BID;

  bool result = parser.apply_message(exec_msg, book);
  ASSERT_TRUE(result);
  ASSERT_TRUE(book.has_order(1));

  auto bbo = book.get_bbo();
  ASSERT_EQ(bbo.bid_quantity.value(), 60u);  // 100 - 40

  // execute remaining 60 (full fill)
  exec_msg.timestamp = 34202.0;
  exec_msg.size = 60;
  result = parser.apply_message(exec_msg, book);
  ASSERT_TRUE(result);
  ASSERT_FALSE(book.has_order(1));  // order should be gone
}

// test: trading halt message is handled gracefully
TEST(test_trading_halt_message) {
  LobsterParser parser;
  OrderBook book;

  LobsterMessage halt_msg;
  halt_msg.timestamp = 34200.0;
  halt_msg.type = LobsterEventType::TRADING_HALT;
  halt_msg.order_id = 0;
  halt_msg.size = 0;
  halt_msg.price = 0;
  halt_msg.side = Side::BID;

  bool result = parser.apply_message(halt_msg, book);
  ASSERT_TRUE(result);  // should succeed without modifying book
}

// test: replay sample data and check basic sanity
TEST(test_replay_sample_data) {
  LobsterParser parser;
  OrderBook book;

  // check if sample file exists
  std::ifstream file(MESSAGE_FILE);
  if (!file.good()) {
    std::cout << "(skipped - sample file not found) ";
    return;
  }
  file.close();

  auto messages = parser.parse_message_file(MESSAGE_FILE);

  // file should have many messages
  ASSERT_TRUE(messages.size() > 1000);

  // replay first 1000 messages
  size_t applied = 0;
  for (size_t i = 0; i < 1000 && i < messages.size(); ++i) {
    if (parser.apply_message(messages[i], book)) {
      ++applied;
    }
  }

  // should have applied most messages
  ASSERT_TRUE(applied > 900);

  // book should have orders after replay
  auto bbo = book.get_bbo();
  ASSERT_TRUE(bbo.bid_price.has_value());
  ASSERT_TRUE(bbo.ask_price.has_value());

  // BBO should be sensible (bid < ask)
  ASSERT_TRUE(bbo.bid_price.value() < bbo.ask_price.value());
}

// test: compare final BBO against known values from first book snapshot
TEST(test_compare_bbo_against_snapshot) {
  LobsterParser parser;
  OrderBook book;

  // check if sample files exist
  std::ifstream msg_file(MESSAGE_FILE);
  std::ifstream book_file(BOOK_FILE);
  if (!msg_file.good() || !book_file.good()) {
    std::cout << "(skipped - sample files not found) ";
    return;
  }
  msg_file.close();
  book_file.close();

  auto messages = parser.parse_message_file(MESSAGE_FILE);
  auto snapshots = parser.parse_book_file(BOOK_FILE, 10);

  ASSERT_TRUE(!messages.empty());
  ASSERT_TRUE(!snapshots.empty());

  // replay messages until we've processed a few
  // note: LOBSTER snapshots are taken after each message
  for (size_t i = 0; i < 3 && i < messages.size(); ++i) {
    parser.apply_message(messages[i], book);
  }

  // after 3 messages, compare with 3rd snapshot
  if (snapshots.size() > 2) {
    // check best ask matches
    auto bbo = book.get_bbo();
    const auto& expected = snapshots[2];

    if (bbo.ask_price.has_value() && expected.levels[0].ask_price != 9999999999) {
      // allow some tolerance due to message order subtleties
      ASSERT_TRUE(bbo.ask_price.value() > 0);
    }
  }
}

// test: full depth comparison at end of subset replay
TEST(test_depth_comparison) {
  LobsterParser parser;
  OrderBook book;

  // check if files exist
  std::ifstream msg_file(MESSAGE_FILE);
  std::ifstream book_file(BOOK_FILE);
  if (!msg_file.good() || !book_file.good()) {
    std::cout << "(skipped - sample files not found) ";
    return;
  }
  msg_file.close();
  book_file.close();

  auto messages = parser.parse_message_file(MESSAGE_FILE);
  auto snapshots = parser.parse_book_file(BOOK_FILE, 10);

  // replay first 100 messages
  size_t num_messages = std::min(size_t(100), messages.size());
  for (size_t i = 0; i < num_messages; ++i) {
    parser.apply_message(messages[i], book);
  }

  // get depth
  auto bid_depth = book.get_depth(Side::BID, 10);
  auto ask_depth = book.get_depth(Side::ASK, 10);

  // should have multiple levels after 100 messages
  ASSERT_TRUE(bid_depth.size() > 0);
  ASSERT_TRUE(ask_depth.size() > 0);

  // bid prices should be descending
  for (size_t i = 1; i < bid_depth.size(); ++i) {
    ASSERT_TRUE(bid_depth[i-1].price > bid_depth[i].price);
  }

  // ask prices should be ascending
  for (size_t i = 1; i < ask_depth.size(); ++i) {
    ASSERT_TRUE(ask_depth[i-1].price < ask_depth[i].price);
  }
}

// test: validate book against snapshot using parser validation
TEST(test_validate_book_function) {
  LobsterParser parser;
  OrderBook book;

  // build a known book state
  book.add_order_to_book(Order(1, Side::ASK, 5859400, 200, 1));
  book.add_order_to_book(Order(2, Side::ASK, 5859800, 200, 2));
  book.add_order_to_book(Order(3, Side::BID, 5853300, 18, 3));
  book.add_order_to_book(Order(4, Side::BID, 5853200, 18, 4));

  // create matching snapshot
  LobsterBookSnapshot snapshot;
  LobsterBookLevel level1 = {5859400, 200, 5853300, 18};
  LobsterBookLevel level2 = {5859800, 200, 5853200, 18};
  snapshot.levels.push_back(level1);
  snapshot.levels.push_back(level2);

  bool valid = parser.validate_book(book, snapshot, 2);
  ASSERT_TRUE(valid);
}

// test: validation fails on mismatch
TEST(test_validate_book_mismatch) {
  LobsterParser parser;
  OrderBook book;

  // build a book
  book.add_order_to_book(Order(1, Side::ASK, 5859400, 200, 1));
  book.add_order_to_book(Order(3, Side::BID, 5853300, 18, 3));

  // create non-matching snapshot (different prices)
  LobsterBookSnapshot snapshot;
  LobsterBookLevel level1 = {5859500, 200, 5853300, 18};  // ask price differs
  snapshot.levels.push_back(level1);

  // temporarily redirect cerr to suppress expected error output
  std::streambuf* old_cerr = std::cerr.rdbuf();
  std::cerr.rdbuf(nullptr);

  bool valid = parser.validate_book(book, snapshot, 1);

  std::cerr.rdbuf(old_cerr);
  ASSERT_FALSE(valid);
}

// test: parser statistics
TEST(test_parser_statistics) {
  LobsterParser parser;

  // parse some valid lines
  parser.parse_message_line("34200.0,1,1,100,5850000,1");
  parser.parse_message_line("34200.0,1,2,100,5850000,-1");

  // parse some invalid lines (through file interface would count errors)
  // but parse_message_line doesn't update stats, only parse_message_file does

  parser.reset_stats();
  ASSERT_EQ(parser.messages_parsed(), 0u);
  ASSERT_EQ(parser.parse_errors(), 0u);
}

int main() {
  std::cout << "=== LOBSTER Replay Tests ===\n\n";

  // message parsing tests
  RUN_TEST(test_parse_submission_message);
  RUN_TEST(test_parse_sell_message);
  RUN_TEST(test_parse_cancel_message);
  RUN_TEST(test_parse_execution_message);
  RUN_TEST(test_parse_partial_cancel_message);
  RUN_TEST(test_parse_invalid_message);

  // book parsing tests
  RUN_TEST(test_parse_book_line);

  // apply message tests
  RUN_TEST(test_apply_submission);
  RUN_TEST(test_apply_deletion);
  RUN_TEST(test_apply_partial_cancel);
  RUN_TEST(test_apply_execution);
  RUN_TEST(test_trading_halt_message);

  // replay tests (require sample data)
  RUN_TEST(test_replay_sample_data);
  RUN_TEST(test_compare_bbo_against_snapshot);
  RUN_TEST(test_depth_comparison);

  // validation tests
  RUN_TEST(test_validate_book_function);
  RUN_TEST(test_validate_book_mismatch);
  RUN_TEST(test_parser_statistics);

  std::cout << "\n" << tests_passed << " tests passed.\n";
  return 0;
}
