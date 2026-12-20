#pragma once
#include "models/User.hpp"

namespace trustbank {

class Admin final : public User {
public:
    using User::User;
    std::string role() const override { return "admin"; }
};

}  // namespace trustbank
