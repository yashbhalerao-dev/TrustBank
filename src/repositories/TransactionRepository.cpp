#include "repositories/TransactionRepository.hpp"

#include <algorithm>

#include "database/Statement.hpp"
#include "utils/Exceptions.hpp"

namespace trustbank {
namespace {

constexpr const char* kCols =
    "id, reference, account_id, counterparty_account_id, type, amount, balance_after, description, created_at";

Transaction mapRow(const Statement& s) {
    std::optional<std::int64_t> cp;
    if (!s.isNull(3)) cp = s.getInt(3);
    return Transaction(s.getInt(0), s.getText(1), s.getInt(2), cp, transactionTypeFromString(s.getText(4)),
                       s.getInt(5), s.getInt(6), s.getText(7), s.getText(8));
}

std::string likePattern(const std::string& q) {
    std::string out = "%";
    for (char c : q) {
        if (c == '%' || c == '_' || c == '\\') out += '\\';
        out += c;
    }
    return out + "%";
}

// Builds " WHERE ..." plus the values to bind, in order, as text/int variants.
struct Where {
    std::string sql;
    std::vector<std::string> texts;     // bound as text, in placeholder order of `kinds`
    std::vector<std::int64_t> ints;
    std::vector<bool> isInt;            // per placeholder: true => take next from ints, else from texts
};

void addCond(Where& w, const std::string& cond) {
    w.sql += (w.sql.empty() ? " WHERE " : " AND ") + cond;
}

Where buildWhere(const TransactionRepository::Filter& f) {
    Where w;
    if (f.restrictToAccounts || !f.accountIds.empty()) {
        if (f.accountIds.empty()) {
            addCond(w, "0 = 1");  // restricted to an empty set => nothing matches
        } else {
            std::string in = "account_id IN (";
            for (std::size_t i = 0; i < f.accountIds.size(); ++i) {
                in += (i ? ",?" : "?");
                w.ints.push_back(f.accountIds[i]);
                w.isInt.push_back(true);
            }
            addCond(w, in + ")");
        }
    }
    if (f.type) {
        addCond(w, "type = ?");
        w.texts.push_back(toString(*f.type));
        w.isInt.push_back(false);
    }
    if (!f.referenceContains.empty()) {
        addCond(w, "reference LIKE ? ESCAPE '\\'");
        w.texts.push_back(likePattern(f.referenceContains));
        w.isInt.push_back(false);
    }
    if (!f.fromDate.empty()) {
        addCond(w, "created_at >= ?");
        w.texts.push_back(f.fromDate);
        w.isInt.push_back(false);
    }
    if (!f.toDate.empty()) {
        addCond(w, "created_at < date(?, '+1 day')");
        w.texts.push_back(f.toDate);
        w.isInt.push_back(false);
    }
    return w;
}

// Binds the Where values starting at index 1; returns the next free index.
int bindWhere(Statement& s, const Where& w) {
    int idx = 1;
    std::size_t ti = 0, ii = 0;
    for (bool isInt : w.isInt) {
        if (isInt) s.bind(idx++, w.ints[ii++]);
        else s.bind(idx++, w.texts[ti++]);
    }
    return idx;
}

}  // namespace

std::int64_t TransactionRepository::insert(const std::string& reference, std::int64_t accountId,
                                           std::optional<std::int64_t> counterparty, TransactionType type,
                                           Money amount, Money balanceAfter, const std::string& description) {
    Statement s(db_,
                "INSERT INTO transactions (reference, account_id, counterparty_account_id, type, amount, balance_after, description) "
                "VALUES (?, ?, ?, ?, ?, ?, ?)");
    s.bind(1, reference).bind(2, accountId);
    if (counterparty) s.bind(3, *counterparty); else s.bind(3, nullptr);
    s.bind(4, toString(type)).bind(5, amount).bind(6, balanceAfter).bind(7, description).execute();
    return db_.lastInsertId();
}

std::optional<Transaction> TransactionRepository::findById(std::int64_t id) {
    Statement s(db_, std::string("SELECT ") + kCols + " FROM transactions WHERE id = ?");
    s.bind(1, id);
    if (!s.step()) return std::nullopt;
    return mapRow(s);
}

bool TransactionRepository::referenceExists(const std::string& reference) {
    Statement s(db_, "SELECT 1 FROM transactions WHERE reference = ?");
    s.bind(1, reference);
    return s.step();
}

TransactionRepository::Page TransactionRepository::query(const Filter& f) {
    const Where w = buildWhere(f);
    Page page;
    {
        Statement c(db_, "SELECT COUNT(*) FROM transactions" + w.sql);
        bindWhere(c, w);
        c.step();
        page.total = c.getInt(0);
    }
    // Sort column comes from a whitelist, never from raw user input.
    std::string col = "created_at";
    if (f.sortBy == "amount") col = "amount";
    else if (f.sortBy == "type") col = "type";
    else if (f.sortBy == "reference") col = "reference";
    const std::string dir = f.descending ? "DESC" : "ASC";

    const int pageSize = std::clamp(f.pageSize, 1, 100);
    const int pageNo = std::max(f.page, 1);
    Statement s(db_, std::string("SELECT ") + kCols + " FROM transactions" + w.sql + " ORDER BY " + col + " " +
                         dir + ", id " + dir + " LIMIT ? OFFSET ?");
    int idx = bindWhere(s, w);
    s.bind(idx, pageSize).bind(idx + 1, static_cast<std::int64_t>(pageNo - 1) * pageSize);
    while (s.step()) page.items.push_back(mapRow(s));
    return page;
}

TransactionRepository::Summary TransactionRepository::summarize(const Filter& f) {
    const Where w = buildWhere(f);
    Statement s(db_,
                "SELECT COUNT(*), "
                "COALESCE(SUM(CASE WHEN type='deposit' THEN amount END),0), "
                "COALESCE(SUM(CASE WHEN type='withdrawal' THEN amount END),0), "
                "COALESCE(SUM(CASE WHEN type='transfer_out' THEN amount END),0), "
                "COALESCE(SUM(CASE WHEN type='transfer_in' THEN amount END),0) FROM transactions" + w.sql);
    bindWhere(s, w);
    s.step();
    Summary out;
    out.count = s.getInt(0);
    out.totalDeposits = s.getInt(1);
    out.totalWithdrawals = s.getInt(2);
    out.totalTransfersOut = s.getInt(3);
    out.totalTransfersIn = s.getInt(4);
    return out;
}

}  // namespace trustbank
