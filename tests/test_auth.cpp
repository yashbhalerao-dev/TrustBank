#include <chrono>
#include <memory>
#include <thread>

#include "database/Database.hpp"
#include "database/Statement.hpp"
#include "repositories/SessionRepository.hpp"
#include "services/AuthService.hpp"
#include "test_framework.hpp"
#include "utils/Crypto.hpp"
#include "utils/Exceptions.hpp"
#include "utils/PasswordHasher.hpp"
#include "utils/RateLimiter.hpp"
#include "utils/Validators.hpp"

using namespace trustbank;

namespace {

std::unique_ptr<Database> authDb() {
    auto db = std::make_unique<Database>(":memory:");
    db->initializeSchema();
    return db;
}

const char* kIp = "127.0.0.1";

std::int64_t reg(AuthService& a, const std::string& email = "asha@example.com", const std::string& pw = "Secret123") {
    return a.registerCustomer("Asha Rao", email, "9876543210", pw, kIp);
}

}  // namespace

TEST(crypto_sha256_known_vectors) {
    CHECK_EQ(crypto::sha256Hex("abc"), std::string("ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"));
    CHECK_EQ(crypto::sha256Hex(""), std::string("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"));
    CHECK_EQ(crypto::sha256Hex("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq"),
             std::string("248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1"));
}

TEST(crypto_random_and_constant_time_compare) {
    const auto a = crypto::randomHex(32);
    const auto b = crypto::randomHex(32);
    CHECK_EQ(a.size(), std::size_t(64));
    CHECK(a != b);
    CHECK(crypto::constantTimeEquals("abc", "abc"));
    CHECK(!crypto::constantTimeEquals("abc", "abd"));
    CHECK(!crypto::constantTimeEquals("abc", "abcd"));
}

TEST(password_hasher_argon2id_roundtrip) {
    const std::string h1 = PasswordHasher::hash("Secret123");
    const std::string h2 = PasswordHasher::hash("Secret123");
    CHECK(h1.rfind("$argon2id$", 0) == 0);
    CHECK(h1 != h2);  // random salt
    CHECK(PasswordHasher::verify(h1, "Secret123"));
    CHECK(!PasswordHasher::verify(h1, "secret123"));
    CHECK(!PasswordHasher::verify("", "Secret123"));
    CHECK(!PasswordHasher::verify("not-a-hash", "Secret123"));
    CHECK(h1.find("Secret123") == std::string::npos);
}

TEST(validators_accept_and_reject) {
    CHECK_EQ(validate::email("  Asha.Rao+x@Example.COM "), std::string("asha.rao+x@example.com"));
    for (const char* bad : {"", "plain", "a@b", "@x.com", "a@@x.com", "a b@x.com", "a@x..com", "a@.com", "a'--@x.com"}) {
        CHECK_THROWS_AS(validate::email(bad), ValidationException);
    }
    CHECK_EQ(validate::fullName("  Asha Rao "), std::string("Asha Rao"));
    CHECK_THROWS_AS(validate::fullName("A"), ValidationException);
    CHECK_THROWS_AS(validate::fullName("<script>x</script>"), ValidationException);
    CHECK_EQ(validate::phone(""), std::string(""));
    CHECK_EQ(validate::phone("+91 98765-43210"), std::string("+919876543210"));
    CHECK_THROWS_AS(validate::phone("12345"), ValidationException);
    CHECK_THROWS_AS(validate::phone("98765abcde"), ValidationException);
    validate::password("Secret123");
    CHECK_THROWS_AS(validate::password("short1"), ValidationException);
    CHECK_THROWS_AS(validate::password("onlyletters"), ValidationException);
    CHECK_THROWS_AS(validate::password("12345678"), ValidationException);
    CHECK_THROWS_AS(validate::password(std::string(200, 'a') + "1"), ValidationException);
}

TEST(rate_limiter_window_and_reset) {
    RateLimiter rl(2, std::chrono::milliseconds(150));
    CHECK(rl.allowed("k"));
    rl.record("k");
    rl.record("k");
    CHECK(!rl.allowed("k"));
    CHECK(rl.retryAfterSeconds("k") >= 1);
    CHECK(rl.allowed("other"));  // keys are independent
    std::this_thread::sleep_for(std::chrono::milliseconds(220));
    CHECK(rl.allowed("k"));      // window slid past both events
    CHECK(rl.hit("h"));
    CHECK(rl.hit("h"));
    CHECK(!rl.hit("h"));         // third within the window is refused
    rl.reset("h");
    CHECK(rl.hit("h"));
}

TEST(session_repository_lifecycle_and_expiry) {
    auto db = authDb();
    SessionRepository s(*db);
    s.create("h1", 7, "customer", "csrf1", 30);
    auto found = s.find("h1");
    CHECK(found.has_value());
    CHECK_EQ(found->userId, std::int64_t(7));
    CHECK_EQ(found->csrfToken, std::string("csrf1"));
    CHECK(!s.find("nope").has_value());
    s.create("expired", 7, "customer", "c", -1);  // already past
    CHECK(!s.find("expired").has_value());
    CHECK_EQ(s.purgeExpired(), 1);
    s.create("h2", 7, "customer", "c2", 30);
    s.create("h3", 8, "customer", "c3", 30);
    s.removeForUser("customer", 7, "h2");     // keeps h2, drops h1
    CHECK(!s.find("h1").has_value());
    CHECK(s.find("h2").has_value());
    CHECK(s.find("h3").has_value());
    s.remove("h2");
    CHECK(!s.find("h2").has_value());
}

TEST(auth_register_login_authenticate_logout) {
    auto db = authDb();
    AuthService a(*db, 30);
    reg(a);
    const auto login = a.login("customer", "ASHA@example.com", "Secret123", kIp);  // case-insensitive e-mail
    CHECK_EQ(login.token.size(), std::size_t(64));
    CHECK_EQ(login.role, std::string("customer"));
    const auto info = a.authenticate(login.token);
    CHECK_EQ(info.userId, login.userId);
    CHECK_EQ(info.csrfToken, login.csrfToken);
    {   // the raw token is never stored, only its hash
        Statement s(*db, "SELECT COUNT(*) FROM sessions WHERE id = ?");
        s.bind(1, login.token);
        s.step();
        CHECK_EQ(s.getInt(0), std::int64_t(0));
    }
    a.logout(login.token);
    CHECK_THROWS_AS(a.authenticate(login.token), AuthenticationException);
}

TEST(auth_registration_rules) {
    auto db = authDb();
    AuthService a(*db, 30);
    reg(a);
    CHECK_THROWS_AS(reg(a), ConflictException);                          // duplicate
    CHECK_THROWS_AS(reg(a, "ASHA@EXAMPLE.COM"), ConflictException);      // case-insensitive duplicate
    CHECK_THROWS_AS(reg(a, "b@example.com", "weak"), ValidationException);
    CHECK_THROWS_AS(reg(a, "not-an-email"), ValidationException);
    // Stored value is an Argon2id hash, never the password.
    CustomerRepository r(*db);
    const auto c = r.findByEmail("asha@example.com");
    CHECK(c.has_value());
    CHECK(c->passwordHash().rfind("$argon2id$", 0) == 0);
    CHECK(c->passwordHash().find("Secret123") == std::string::npos);
}

TEST(auth_failures_are_uniform_and_lock_out) {
    auto db = authDb();
    AuthService a(*db, 30);
    reg(a);
    std::string wrongPw, noUser;
    try { a.login("customer", "asha@example.com", "Wrong1234", kIp); } catch (const AuthenticationException& e) { wrongPw = e.what(); }
    try { a.login("customer", "ghost@example.com", "Wrong1234", kIp); } catch (const AuthenticationException& e) { noUser = e.what(); }
    CHECK(!wrongPw.empty());
    CHECK_EQ(wrongPw, noUser);  // no user enumeration
    for (int i = 0; i < 4; ++i) {
        CHECK_THROWS_AS(a.login("customer", "asha@example.com", "Wrong1234", kIp), AuthenticationException);
    }
    // 5 failures (1 + 4) recorded for this e-mail -> even the right password is now refused.
    CHECK_THROWS_AS(a.login("customer", "asha@example.com", "Secret123", kIp), TooManyRequestsException);
    // A different account is unaffected.
    reg(a, "other@example.com");
    a.login("customer", "other@example.com", "Secret123", "10.0.0.9");
}

TEST(auth_disabled_customer_blocked_everywhere) {
    auto db = authDb();
    AuthService a(*db, 30);
    const auto id = reg(a);
    const auto login = a.login("customer", "asha@example.com", "Secret123", kIp);
    CustomerRepository(*db).setStatus(id, "disabled");
    CHECK_THROWS_AS(a.authenticate(login.token), AuthenticationException);  // live session dies
    try {
        a.login("customer", "asha@example.com", "Secret123", kIp);
        CHECK(false);
    } catch (const TrustBankException& e) {
        CHECK_EQ(e.code(), std::string("ACCOUNT_DISABLED"));
        CHECK_EQ(e.httpStatus(), 403);
    }
}

TEST(auth_change_password_revokes_other_sessions) {
    auto db = authDb();
    AuthService a(*db, 30);
    const auto id = reg(a);
    const auto s1 = a.login("customer", "asha@example.com", "Secret123", kIp);
    const auto s2 = a.login("customer", "asha@example.com", "Secret123", kIp);
    const auto info1 = a.authenticate(s1.token);
    try { a.changePassword(id, "WrongOld1", "NewSecret456", info1.idHash); CHECK(false); }
    catch (const TrustBankException& e) { CHECK_EQ(e.code(), std::string("INVALID_CURRENT_PASSWORD")); }
    CHECK_THROWS_AS(a.changePassword(id, "Secret123", "Secret123", info1.idHash), ValidationException);
    CHECK_THROWS_AS(a.changePassword(id, "Secret123", "weak", info1.idHash), ValidationException);
    a.changePassword(id, "Secret123", "NewSecret456", info1.idHash);
    a.authenticate(s1.token);                                               // current session survives
    CHECK_THROWS_AS(a.authenticate(s2.token), AuthenticationException);    // other device signed out
    CHECK_THROWS_AS(a.login("customer", "asha@example.com", "Secret123", kIp), AuthenticationException);
    a.login("customer", "asha@example.com", "NewSecret456", kIp);
}

TEST(auth_admin_seed_and_role_separation) {
    auto db = authDb();
    AuthService a(*db, 30);
    CHECK(a.seedAdminIfEmpty("boss@bank.test", "AdminPass123"));
    CHECK(!a.seedAdminIfEmpty("second@bank.test", "AdminPass123"));  // only when no admin exists
    const auto adm = a.login("admin", "boss@bank.test", "AdminPass123", kIp);
    CHECK_EQ(a.authenticate(adm.token).role, std::string("admin"));
    reg(a, "cust@example.com");
    // Credentials are not interchangeable between the two roles.
    CHECK_THROWS_AS(a.login("admin", "cust@example.com", "Secret123", kIp), AuthenticationException);
    CHECK_THROWS_AS(a.login("customer", "boss@bank.test", "AdminPass123", kIp), AuthenticationException);
}

TEST(auth_rejects_malformed_tokens) {
    auto db = authDb();
    AuthService a(*db, 30);
    for (const std::string& t : {std::string(), std::string("abc"), std::string(64, 'g'), std::string(64, 'a'),
                                std::string("' OR 1=1 --")}) {
        CHECK_THROWS_AS(a.authenticate(t), AuthenticationException);
    }
}
