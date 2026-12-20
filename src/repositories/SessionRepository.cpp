#include "repositories/SessionRepository.hpp"

#include "database/Statement.hpp"

namespace trustbank {
namespace {
constexpr const char* kNow = "strftime('%Y-%m-%dT%H:%M:%fZ','now')";

std::string modifier(int minutes) { return (minutes >= 0 ? "+" : "") + std::to_string(minutes) + " minutes"; }
}  // namespace

void SessionRepository::create(const std::string& idHash, std::int64_t userId, const std::string& role,
                               const std::string& csrfToken, int ttlMinutes) {
    Statement s(db_, "INSERT INTO sessions (id, user_id, role, csrf_token, expires_at) VALUES (?, ?, ?, ?, "
                     "strftime('%Y-%m-%dT%H:%M:%fZ','now', ?))");
    s.bind(1, idHash).bind(2, userId).bind(3, role).bind(4, csrfToken).bind(5, modifier(ttlMinutes)).execute();
}

std::optional<SessionRepository::Session> SessionRepository::find(const std::string& idHash) {
    Statement s(db_, std::string("SELECT id, user_id, role, csrf_token, expires_at FROM sessions WHERE id = ? AND expires_at > ") + kNow);
    s.bind(1, idHash);
    if (!s.step()) return std::nullopt;
    Session out;
    out.id = s.getText(0);
    out.userId = s.getInt(1);
    out.role = s.getText(2);
    out.csrfToken = s.getText(3);
    out.expiresAt = s.getText(4);
    return out;
}

void SessionRepository::touch(const std::string& idHash, int ttlMinutes) {
    Statement s(db_, "UPDATE sessions SET expires_at = strftime('%Y-%m-%dT%H:%M:%fZ','now', ?) WHERE id = ?");
    s.bind(1, modifier(ttlMinutes)).bind(2, idHash).execute();
}

void SessionRepository::remove(const std::string& idHash) {
    Statement s(db_, "DELETE FROM sessions WHERE id = ?");
    s.bind(1, idHash).execute();
}

void SessionRepository::removeForUser(const std::string& role, std::int64_t userId, const std::string& exceptIdHash) {
    Statement s(db_, "DELETE FROM sessions WHERE role = ? AND user_id = ? AND id <> ?");
    s.bind(1, role).bind(2, userId).bind(3, exceptIdHash).execute();
}

int SessionRepository::purgeExpired() {
    Statement s(db_, std::string("DELETE FROM sessions WHERE expires_at <= ") + kNow);
    s.execute();
    return db_.changes();
}

}  // namespace trustbank
