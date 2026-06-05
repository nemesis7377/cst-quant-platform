#include "strategy.hpp"

#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <string_view>
#include <vector>

namespace {

inline constexpr std::size_t WINDOW = 64;

inline constexpr double ENTRY_Z = 2.0;
inline constexpr double EXIT_Z  = 0.5;

inline constexpr double ENTRY_Z2 = ENTRY_Z * ENTRY_Z;
inline constexpr double EXIT_Z2  = EXIT_Z * EXIT_Z;

inline constexpr double EPSILON_STDDEV = 1e-9;
inline constexpr double INV_WINDOW = 1.0 / WINDOW;

struct alignas(64) SymbolState {
    double mids[WINDOW]{};

    double sum = 0.0;
    double sum_sq = 0.0;

    std::uint32_t count = 0;
    std::uint32_t head = 0;

    std::int32_t position = 0;
};

class SpecStrategy : public csot::Strategy {
public:
    std::vector<csot::Order> on_tick(const csot::Tick& t) override {
        // const std::uint32_t id = symbol_id(t.symbol);
        auto& st = states_[symbol_id(t.symbol)];

        const double mid = (t.bid_px + t.ask_px) * 0.5;

        if (st.count < WINDOW) {
            st.mids[st.head] = mid;

            st.sum += mid;
            st.sum_sq += mid * mid;

            st.head = (st.head + 1) & (WINDOW - 1);
            ++st.count;

            if (st.count < WINDOW) {
                return {};
            }
        } else {
            const double old = st.mids[st.head];

            st.sum += mid - old;
            st.sum_sq += mid * mid - old * old;

            st.mids[st.head] = mid;
            st.head = (st.head + 1) & (WINDOW - 1);
        }

        const double mean = st.sum * INV_WINDOW;

        double variance =
            st.sum_sq * INV_WINDOW - mean * mean;

        variance = std::max(variance , 0.0);

        if (variance < EPSILON_STDDEV * EPSILON_STDDEV) {
            return {};
        }

        const double diff = mid - mean;
        const double diff2 = diff * diff;
        const double entry_threshold = 4.0 * variance;
        const double exit_threshold  = 0.25 * variance;
        if (st.position == 0) {

            if (diff > 0.0 &&
                diff2 >= entry_threshold) {
                return {
                    csot::Order{
                        csot::Order::Side::SELL,
                        t.symbol,
                        t.bid_px,
                        1
                    }
                };
            }

            if (diff < 0.0 &&
                diff2 >= entry_threshold) {
                return {
                    csot::Order{
                        csot::Order::Side::BUY,
                        t.symbol,
                        t.ask_px,
                        1
                    }
                };
            }

            return {};
        }

        if (st.position > 0 &&
            diff2 <= exit_threshold) {
            return {
                csot::Order{
                    csot::Order::Side::SELL,
                    t.symbol,
                    t.bid_px,
                    static_cast<std::uint32_t>(st.position)
                }
            };
        }

        if (st.position < 0 &&
            diff2 <= exit_threshold) {
            return {
                csot::Order{
                    csot::Order::Side::BUY,
                    t.symbol,
                    t.ask_px,
                    static_cast<std::uint32_t>(-st.position)
                }
            };
        }

        return {};
    }

    void on_fill(const csot::Order& o,
                 double,
                 std::uint32_t fill_qty) override {
        // const std::uint32_t id = symbol_id(o.symbol);
        auto& st = states_[symbol_id(o.symbol)];

        st.position += (1 - (static_cast<int>(o.side) << 1))
             * static_cast<int32_t>(fill_qty);
    }

private:
    std::array<SymbolState, 64> states_{};
    std::array<std::string_view, 64> symbols_{};
    std::uint32_t symbol_count_ = 0;
    __attribute__((always_inline))
    inline uint32_t symbol_id(std::string_view s)
    {
        uint32_t x = 0;

        for(size_t i = 3; i < s.size(); ++i)
            x = x * 10 + (s[i] - '0');

        return x;
    }
    // __attribute__((always_inline))
    // inline std::uint32_t get_symbol_id(std::string_view s)
    // {
    //     for (std::uint32_t i = 0; i < symbol_count_; ++i) {
    //         if (symbols_[i] == s) {
    //             return i;
    //         }
    //     }

    //     if (symbol_count_ == 64) {
    //         std::abort();
    //     }

    //     symbols_[symbol_count_] = s;
    //     return symbol_count_++;
    // }
};

} // namespace

extern "C" csot::Strategy* create_strategy() {
    return new SpecStrategy();
}