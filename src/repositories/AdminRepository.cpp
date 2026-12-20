#include "repositories/AdminRepository.hpp"

#include "database/Statement.hpp"
#include "utils/Exceptions.hpp"

namespace trustbank {
namespace {
Admin mapRow(const Statement& s) {
    return Admin(s.getInt(0), s.getText(1), s.getText(2), s.getText(3), s.getText(4));
}
constexpr const char* kCols = "id, full_name, email, password_hash, created_at";
}  // namespace

std::int64_t AdminRepository::create(const std::string& fullName, const std::string& email,
                                     const std::string& passwordHash) {
    try {
        Statement s(db_, "INSERT INTO admins (full_name, email, password_hash) VALUES (?, ?, ?)");
        s.bind(1, fullName).bind(2, email).bind(3, passwordHash).execute();
        return db_.lastInsertId();
    } catch (const ConflictException& e) {
        if (e.code() == "DUPLICATE_ENTRY") throw ConflictException("An admin with this email already exists.", "EMAIL_EXISTS");
        throw;
    }
}

std::optional<Admin> AdminRepository::findById(std::int64_t id) {
    Statement s(db_, std::string("SELECT ") + kCols + " FROM admins WHERE id = ?");
    s.bind(1, id);
    if (!s.step()) return std::nullopt;
    return mapRow(s);
}

std::optional<Admin> AdminRepository::findByEmail(const std::string& email) {
    Statement s(db_, std::string("SELECT ") + kCols + " FROM admins WHERE email = ?");
    s.bind(1, email);
    if (!s.step()) return std::nullopt;
    return mapRow(s);
}

std::int64_t AdminRepository::count() {
    Statement s(db_, "SELECT COUNT(*) FROM admins");
    s.step();
    return s.getInt(0);
}

}  // namespace trustbank
