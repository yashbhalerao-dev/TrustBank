# TrustBank Class Diagram (domain layer)

```mermaid
classDiagram
    class User {
        <<abstract>>
        +id() int64
        +fullName() string
        +email() string
        +role() string*
    }
    class Customer {
        -phone
        -status
        -accounts : vector~unique_ptr~Account~~
        +addAccount(unique_ptr~Account~)
        +totalBalance() Money
    }
    class Admin
    class Account {
        <<abstract>>
        -balance_ : Money (paise)
        -status_
        -liveInstances_ : static atomic~int~
        +deposit(Money)
        +withdraw(Money)
        +canWithdraw(Money) bool
        +block() Account&
        +activate() Account&
        +type() AccountType*
        +withdrawableAmount() Money*
        +describeRules() string*
        #validateWithdrawal(Money)* 
        +liveInstances()$ int
    }
    class SavingsAccount {
        min balance Rs.500
        max Rs.50,000 per withdrawal
    }
    class CurrentAccount {
        overdraft up to Rs.10,000
    }
    class AccountFactory {
        +create(...)$ unique_ptr~Account~
    }
    class Transaction
    User <|-- Customer
    User <|-- Admin
    Account <|-- SavingsAccount
    Account <|-- CurrentAccount
    Customer "1" *-- "0..*" Account : owns (composition)
    AccountFactory ..> Account : creates
    Transaction ..> Account : accountId
```

Layering: `Controller -> Service -> Repository -> Database`. Repositories hold a reference to `Database` (aggregation, not ownership).
