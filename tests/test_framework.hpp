#pragma once
// Minimal dependency-free test harness: TEST(name) { CHECK(...); }
#include <functional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace tbtest {

struct Failure : std::runtime_error {
    using std::runtime_error::runtime_error;
};
struct Case {
    std::string name;
    std::function<void()> fn;
};
inline std::vector<Case>& registry() {
    static std::vector<Case> r;
    return r;
}
struct Registrar {
    Registrar(const char* name, std::function<void()> fn) { registry().push_back({name, std::move(fn)}); }
};

}  // namespace tbtest

#define TB_CONCAT2(a, b) a##b
#define TB_CONCAT(a, b) TB_CONCAT2(a, b)
#define TEST(name)                                                              \
    static void name();                                                         \
    static tbtest::Registrar TB_CONCAT(reg_, name)(#name, name);                \
    static void name()

#define CHECK(cond)                                                                           \
    do {                                                                                      \
        if (!(cond)) {                                                                        \
            std::ostringstream tb_os;                                                         \
            tb_os << __FILE__ << ":" << __LINE__ << ": CHECK failed: " #cond;                 \
            throw tbtest::Failure(tb_os.str());                                               \
        }                                                                                     \
    } while (0)

#define CHECK_EQ(a, b)                                                                        \
    do {                                                                                      \
        auto tb_a = (a);                                                                      \
        auto tb_b = (b);                                                                      \
        if (!(tb_a == tb_b)) {                                                                \
            std::ostringstream tb_os;                                                         \
            tb_os << __FILE__ << ":" << __LINE__ << ": CHECK_EQ failed: " #a " == " #b        \
                  << " (" << tb_a << " vs " << tb_b << ")";                                   \
            throw tbtest::Failure(tb_os.str());                                               \
        }                                                                                     \
    } while (0)

#define CHECK_THROWS_AS(expr, ExType)                                                         \
    do {                                                                                      \
        bool tb_caught = false;                                                               \
        try {                                                                                 \
            expr;                                                                             \
        } catch (const ExType&) {                                                             \
            tb_caught = true;                                                                 \
        } catch (...) {                                                                       \
        }                                                                                     \
        if (!tb_caught) {                                                                     \
            std::ostringstream tb_os;                                                         \
            tb_os << __FILE__ << ":" << __LINE__ << ": expected " #ExType " from " #expr;     \
            throw tbtest::Failure(tb_os.str());                                               \
        }                                                                                     \
    } while (0)
