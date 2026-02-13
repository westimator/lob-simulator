// include/replay_state.hpp
#ifndef REPLAY_STATE_HPP
#define REPLAY_STATE_HPP

#include <atomic>
#include <cstddef>

/**
 * @brief Shared state between replay thread and TUI thread.
 *
 * Uses atomics for lock-free access to replay control and progress.
 */
struct ReplayState {
  std::atomic<size_t> current_msg{0};
  size_t total_msgs{0};
  std::atomic<double> speed{1.0};
  std::atomic<bool> paused{false};
  std::atomic<bool> finished{false};
  std::atomic<bool> quit_requested{false};
  std::atomic<bool> restart_requested{false};

  ReplayState() = default;

  explicit ReplayState(size_t total)
      : total_msgs(total)
  {}

  /**
   * @brief Get progress as a fraction [0, 1].
   */
  double progress() const {
    if (total_msgs == 0) return 0.0;
    return static_cast<double>(current_msg.load()) / static_cast<double>(total_msgs);
  }

  /**
   * @brief Advance to next message.
   */
  void advance() {
    current_msg.fetch_add(1);
  }

  /**
   * @brief Toggle pause state (atomic).
   */
  void toggle_pause() {
    bool expected = paused.load();
    while (!paused.compare_exchange_weak(expected, !expected)) {
      // expected is updated to current value on failure, retry with new value
    }
  }

  /**
   * @brief Check if paused.
   */
  bool is_paused() const {
    return paused.load();
  }

  /**
   * @brief Check if finished.
   */
  bool is_finished() const {
    return finished.load();
  }

  /**
   * @brief Check if quit requested.
   */
  bool should_quit() const {
    return quit_requested.load();
  }

  /**
   * @brief Mark replay as finished.
   */
  void mark_finished() {
    finished.store(true);
  }

  /**
   * @brief Request quit.
   */
  void request_quit() {
    quit_requested.store(true);
  }

  /**
   * @brief Request restart.
   */
  void request_restart() {
    restart_requested.store(true);
  }

  /**
   * @brief Check if restart requested.
   */
  bool should_restart() const {
    return restart_requested.load();
  }

  /**
   * @brief Reset state for restart.
   */
  void reset() {
    current_msg.store(0);
    paused.store(false);
    finished.store(false);
    restart_requested.store(false);
  }

  /**
   * @brief Get current speed multiplier.
   */
  double get_speed() const {
    return speed.load();
  }

  /**
   * @brief Set speed multiplier.
   */
  void set_speed(double s) {
    if (s > 0.0) {
      speed.store(s);
    }
  }

  /**
   * @brief Increase speed by factor (atomic).
   */
  void speed_up(double factor = 2.0) {
    double expected = speed.load();
    double desired;
    do {
      desired = expected * factor;
    } while (!speed.compare_exchange_weak(expected, desired));
  }

  /**
   * @brief Decrease speed by factor (atomic).
   */
  void slow_down(double factor = 2.0) {
    double expected = speed.load();
    double desired;
    do {
      desired = expected / factor;
      if (desired < 0.1) return;  // don't go below 0.1x
    } while (!speed.compare_exchange_weak(expected, desired));
  }
};

#endif // REPLAY_STATE_HPP
