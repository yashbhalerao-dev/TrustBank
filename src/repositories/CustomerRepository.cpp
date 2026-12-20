#include "repositories/CustomerRepository.hpp"

#include "database/Statement.hpp"
#include "utils/Exceptions.hpp"

namespace trustbank {
namespace {

constexpr const char* kCols = "id, full_name, email, phone, password_hash, status, created_at";

Customer mapRow(const Statement& s) {
    return Customer(s.getInt(0), s.getText(1), s.getText(2), s.getText(3), s.getText(4), s.getText(5),
                    s.getText(6));
}

// Escapes LIKE wildcards so user search text is matched literally.
std::string likePattern(const std::string& q) {
    std::string out = "%";
    for (char c : q) {
        if (c == '%' || c == '_' || c == '\\') out += '\\';
        out += c;
    }
    return out + "%";
}

}  // namespace

std::int64_t CustomerRepository::create(const std::string& fullName, const std::string& email,
                                        const std::string& phone, const std::string& passwordHash) {
    try {
        Statement s(db_, "INSERT INTO customers (full_name, email, phone, password_hash) VALUES (?, ?, ?, ?)");
        s.bind(1, fullName).bind(2, email).bind(3, phone).bind(4, passwordHash).execute();
        return db_.lastInsertId();
    } catch (const ConflictException& e) {
        if (e.code() == "DUPLICATE_ENTRY") {
            throw ConflictException("An account with this email already exists.", "EMAIL_EXISTS");
        }
        throw;
    }
}

std::optional<Customer> CustomerRepository::findById(std::int64_t id) {
    Statement s(db_, std::string("SELECT ") + kCols + " FROM customers WHERE id = ?");
    s.bind(1, id);
    if (!s.step()) return std::nullopt;
    return mapRow(s);
}

std::optional<Customer> CustomerRepository::findByEmail(const std::string& email) {
    Statement s(db_, std::string("SELECT ") + kCols + " FROM customers WHERE email = ?");
    s.bind(1, email);
    if (!s.step()) return std::nullopt;
    return mapRow(s);
}

bool CustomerRepository::emailExists(const std::string& email) {
    Statement s(db_, "SELECT 1 FROM customers WHERE email = ?");
    s.bind(1, email);
    return s.step();
}

void CustomerRepository::updateProfile(std::int64_t id, const std::string& fullName, const std::string& phone) {
    Statement s(db_, "UPDATE customers SET full_name = ?, phone = ?, updated_at = strftime('%Y-%m-%dT%H:%M:%fZ','now') WHERE id = ?");
    s.bind(1, fullName).bind(2, phone).bind(3, id).execute();
    if (db_.changes() == 0) throw NotFoundException("Customer not found.");
}

void CustomerRepository::updatePasswordHash(std::int64_t id, const std::string& hash) {
    Statement s(db_, "UPDATE customers SET password_hash = ?, updated_at = strftime('%Y-%m-%dT%H:%M:%fZ','now') WHERE id = ?");
    s.bind(1, hash).bind(2, id).execute();
    if (db_.changes() == 0) throw NotFoundException("Customer not found.");
}

void CustomerRepository::setStatus(std::int64_t id, const std::string& status) {
    Statement s(db_, "UPDATE customers SET status = ?, updated_at = strftime('%Y-%m-%dT%H:%M:%fZ','now') WHERE id = ?");
    s.bind(1, status).bind(2, id).execute();
    if (db_.changes() == 0) throw NotFoundException("Customer not found.");
}

std::vector<Customer> CustomerRepository::search(const std::string& query, int limit, int offset) {
    std::string sql = std::string("SELECT ") + kCols + " FROM customers";
    if (!query.empty()) sql += " WHERE full_name LIKE ?1 ESCAPE '\\' OR email LIKE ?1 ESCAPE '\\' OR phone LIKE ?1 ESCAPE '\\'";
    sql += " ORDER BY id DESC LIMIT ?2 OFFSET ?3";
    Statement s(db_, sql);
    s.bind(1, query.empty() ? std::string("%") : likePattern(query)).bind(2, limit).bind(3, offset);
    std::vector<Customer> out;
    while (s.step()) out.push_back(mapRow(s));
    return out;
}

std::int64_t CustomerRepository::count(const std::string& query) {
    std::string sql = "SELECT COUNT(*) FROM customers";
    if (!query.empty()) sql += " WHERE full_name LIKE ?1 ESCAPE '\\' OR email LIKE ?1 ESCAPE '\\' OR phone LIKE ?1 ESCAPE '\\'";
    Statement s(db_, sql);
    if (!query.empty()) s.bind(1, likePattern(query));
    s.step();
    return s.getInt(0);
}

}  // namespace trustbank
