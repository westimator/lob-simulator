// src/lobster_parser.cpp
#include "lobster_parser.hpp"

#include <sstream>
#include <fstream>
#include <iostream>

// helper functions

Side LobsterParser::direction_to_side(int direction) {
  // LOBSTER: 1 = buy (bid), -1 = sell (ask)
  return (direction == 1) ? Side::BID : Side::ASK;
}

int LobsterParser::side_to_direction(Side side) {
  return (side == Side::BID) ? 1 : -1;
}

// message parsing

std::optional<LobsterMessage> LobsterParser::parse_message_line(const std::string& line) {
  // format: timestamp,type,order_id,size,price,direction
  std::istringstream ss(line);
  std::string token;

  LobsterMessage msg;

  // timestamp (seconds since midnight, with decimals)
  if (!std::getline(ss, token, ',')) return std::nullopt;
  try {
    msg.timestamp = std::stod(token);
  } catch (...) {
    return std::nullopt;
  }

  // event type
  if (!std::getline(ss, token, ',')) return std::nullopt;
  int type_int;
  try {
    type_int = std::stoi(token);
  } catch (...) {
    return std::nullopt;
  }

  // validate and convert event type
  switch (type_int) {
    case 1: msg.type = LobsterEventType::SUBMISSION; break;
    case 2: msg.type = LobsterEventType::PARTIAL_CANCEL; break;
    case 3: msg.type = LobsterEventType::DELETION; break;
    case 4: msg.type = LobsterEventType::VISIBLE_EXECUTION; break;
    case 5: msg.type = LobsterEventType::HIDDEN_EXECUTION; break;
    case 7: msg.type = LobsterEventType::TRADING_HALT; break;
    default:
      return std::nullopt;  // unknown event type
  }

  // order ID
  if (!std::getline(ss, token, ',')) return std::nullopt;
  try {
    msg.order_id = std::stoull(token);
  } catch (...) {
    return std::nullopt;
  }

  // size
  if (!std::getline(ss, token, ',')) return std::nullopt;
  try {
    msg.size = static_cast<Quantity>(std::stoul(token));
  } catch (...) {
    return std::nullopt;
  }

  // price (already dollar * 10000 in LOBSTER format)
  if (!std::getline(ss, token, ',')) return std::nullopt;
  try {
    msg.price = std::stoll(token);
  } catch (...) {
    return std::nullopt;
  }

  // direction (1 = buy, -1 = sell)
  if (!std::getline(ss, token, ',')) return std::nullopt;
  int direction;
  try {
    direction = std::stoi(token);
  } catch (...) {
    return std::nullopt;
  }
  msg.side = direction_to_side(direction);

  return msg;
}

std::vector<LobsterMessage> LobsterParser::parse_message_file(const std::string& filepath) {
  std::vector<LobsterMessage> messages;
  std::ifstream file(filepath);

  if (!file.is_open()) {
    std::cerr << "Error: Could not open message file: " << filepath << "\n";
    return messages;
  }

  std::string line;
  size_t line_num = 0;

  while (std::getline(file, line)) {
    ++line_num;
    if (line.empty()) continue;

    auto msg = parse_message_line(line);
    if (msg) {
      messages.push_back(*msg);
      ++messages_parsed_;
    } else {
      ++parse_errors_;
      // uncomment for debugging:
      // std::cerr << "Warning: Failed to parse line " << line_num << "\n";
    }
  }

  return messages;
}

// orderbook parsing

std::optional<LobsterBookSnapshot> LobsterParser::parse_book_line(const std::string& line, size_t num_levels) {
  // format: ask_price_1,ask_size_1,bid_price_1,bid_size_1,...
  // repeated for each level (4 columns per level)
  std::istringstream ss(line);
  std::string token;

  LobsterBookSnapshot snapshot;
  snapshot.levels.reserve(num_levels);

  for (size_t i = 0; i < num_levels; ++i) {
    LobsterBookLevel level;

    // ask price
    if (!std::getline(ss, token, ',')) return std::nullopt;
    try {
      level.ask_price = std::stoll(token);
    } catch (...) {
      return std::nullopt;
    }

    // ask size
    if (!std::getline(ss, token, ',')) return std::nullopt;
    try {
      level.ask_size = static_cast<Quantity>(std::stoul(token));
    } catch (...) {
      return std::nullopt;
    }

    // bid price
    if (!std::getline(ss, token, ',')) return std::nullopt;
    try {
      level.bid_price = std::stoll(token);
    } catch (...) {
      return std::nullopt;
    }

    // bid size
    if (!std::getline(ss, token, ',')) return std::nullopt;
    try {
      level.bid_size = static_cast<Quantity>(std::stoul(token));
    } catch (...) {
      return std::nullopt;
    }

    snapshot.levels.push_back(level);
  }

  return snapshot;
}

std::vector<LobsterBookSnapshot> LobsterParser::parse_book_file(const std::string& filepath, size_t num_levels) {
  std::vector<LobsterBookSnapshot> snapshots;
  std::ifstream file(filepath);

  if (!file.is_open()) {
    std::cerr << "Error: Could not open orderbook file: " << filepath << "\n";
    return snapshots;
  }

  std::string line;
  size_t line_num = 0;

  while (std::getline(file, line)) {
    ++line_num;
    if (line.empty()) continue;

    auto snapshot = parse_book_line(line, num_levels);
    if (snapshot) {
      snapshots.push_back(*snapshot);
    } else {
      std::cerr << "Warning: Failed to parse orderbook line " << line_num << "\n";
    }
  }

  return snapshots;
}

// event application

bool LobsterParser::apply_message(const LobsterMessage& msg, OrderBook& book) {
  // trading halts don't affect the book state directly
  if (msg.is_trading_halt()) {
    return true;
  }

  switch (msg.type) {
    case LobsterEventType::SUBMISSION: {
      // add new order to book (no matching -- LOBSTER data is post-match)
      // convert timestamp from seconds to integer (use microseconds for precision)
      Timestamp ts = static_cast<Timestamp>(msg.timestamp * 1000000.0);
      Order order(msg.order_id, msg.side, msg.price, msg.size, ts);
      return book.add_order_to_book(order);
    }

    case LobsterEventType::PARTIAL_CANCEL: {
      // reduce order quantity
      // LOBSTER gives us the cancelled quantity, need to find current and subtract
      if (!book.has_order(msg.order_id)) {
        // order might have been fully executed already
        return true;
      }
      auto& index = book.index();
      auto it = index.find(msg.order_id);
      if (it == index.end()) return true;

      // get current quantity and reduce by the cancelled amount
      Quantity current_qty = it->second.it->quantity;
      if (msg.size >= current_qty) {
        // this would cancel the entire order
        return book.cancel_order(msg.order_id);
      }
      Quantity new_qty = current_qty - msg.size;
      return book.modify_order(msg.order_id, new_qty);
    }

    case LobsterEventType::DELETION: {
      // full order cancellation
      // if order doesn't exist, it might have been executed -- not an error
      if (!book.has_order(msg.order_id)) {
        return true;
      }
      return book.cancel_order(msg.order_id);
    }

    case LobsterEventType::VISIBLE_EXECUTION:
    case LobsterEventType::HIDDEN_EXECUTION: {
      // execution reduces the passive order's quantity
      // the order might already be gone if fully filled
      if (!book.has_order(msg.order_id)) {
        return true;
      }
      auto& index = book.index();
      auto it = index.find(msg.order_id);
      if (it == index.end()) return true;

      Quantity current_qty = it->second.it->quantity;
      if (msg.size >= current_qty) {
        // full fill -- remove the order
        return book.cancel_order(msg.order_id);
      }
      // partial fill -- reduce quantity
      Quantity new_qty = current_qty - msg.size;
      return book.modify_order(msg.order_id, new_qty);
    }

    case LobsterEventType::TRADING_HALT:
      // already handled above
      return true;
  }

  return false;
}

// validation

bool LobsterParser::validate_book(const OrderBook& book,
                                  const LobsterBookSnapshot& snapshot,
                                  size_t num_levels) const {
  // get depth from both sides
  auto bid_depth = book.get_depth(Side::BID, num_levels);
  auto ask_depth = book.get_depth(Side::ASK, num_levels);

  // compare each level
  for (size_t i = 0; i < num_levels && i < snapshot.levels.size(); ++i) {
    const auto& expected = snapshot.levels[i];

    // check ask side
    if (i < ask_depth.size()) {
      // LOBSTER uses 9999999999 for empty ask levels
      if (expected.ask_price != 9999999999) {
        if (ask_depth[i].price != expected.ask_price ||
            ask_depth[i].quantity != expected.ask_size) {
          std::cerr << "Mismatch at ask level " << (i + 1)
                    << ": expected price=" << expected.ask_price
                    << " size=" << expected.ask_size
                    << ", got price=" << ask_depth[i].price
                    << " size=" << ask_depth[i].quantity << "\n";
          return false;
        }
      }
    } else if (expected.ask_price != 9999999999 && expected.ask_size != 0) {
      std::cerr << "Missing ask level " << (i + 1) << "\n";
      return false;
    }

    // check bid side
    if (i < bid_depth.size()) {
      // LOBSTER uses -9999999999 for empty bid levels
      if (expected.bid_price != -9999999999) {
        if (bid_depth[i].price != expected.bid_price ||
            bid_depth[i].quantity != expected.bid_size) {
          std::cerr << "Mismatch at bid level " << (i + 1)
                    << ": expected price=" << expected.bid_price
                    << " size=" << expected.bid_size
                    << ", got price=" << bid_depth[i].price
                    << " size=" << bid_depth[i].quantity << "\n";
          return false;
        }
      }
    } else if (expected.bid_price != -9999999999 && expected.bid_size != 0) {
      std::cerr << "Missing bid level " << (i + 1) << "\n";
      return false;
    }
  }

  return true;
}
