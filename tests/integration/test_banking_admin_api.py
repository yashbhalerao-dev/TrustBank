import unittest

import common
from common import Client, admin_login, registered_login


def setUpModule():
    common.ensure_server()


class BankingAdminTests(unittest.TestCase):
    def test_account_deposit_withdraw_transfer_history_and_admin(self):
        c, email, pw, user = registered_login(name="Banking Customer")

        st, js = c.post("/api/customer/accounts", {"accountType": "savings"})
        self.assertEqual(st, 201)
        savings = js["data"]["account"]

        st, js = c.post("/api/customer/accounts", {"accountType": "current"})
        self.assertEqual(st, 201)
        current = js["data"]["account"]

        st, js = c.post(f"/api/customer/accounts/{savings['id']}/deposit",
                        {"amount": "1000.00", "description": "Test deposit"})
        self.assertEqual(st, 200)
        self.assertEqual(js["data"]["account"]["balance"], 100000)

        st, js = c.post("/api/customer/transfer", {
            "fromAccountId": savings["id"],
            "toAccountNumber": current["accountNumber"],
            "amount": "100.00",
            "description": "Test transfer",
        })
        self.assertEqual(st, 200)
        self.assertTrue(js["data"]["reference"].startswith("TB-"))

        st, js = c.post(f"/api/customer/accounts/{savings['id']}/withdraw",
                        {"amount": "100.00", "description": "Test withdrawal"})
        self.assertEqual(st, 200)
        self.assertEqual(js["data"]["account"]["balance"], 80000)

        st, js = c.get("/api/customer/transactions?pageSize=20")
        self.assertEqual(st, 200)
        self.assertEqual(js["data"]["total"], 4)
        types = {item["type"] for item in js["data"]["items"]}
        self.assertTrue({"deposit", "withdrawal", "transfer_out", "transfer_in"} <= types)

        st, js = c.post(f"/api/customer/accounts/{savings['id']}/withdraw",
                        {"amount": "900.00"})
        self.assertIn(st, (400, 422), js)

        admin = admin_login()
        st, js = admin.get("/api/admin/stats")
        self.assertEqual(st, 200)
        self.assertGreaterEqual(js["data"]["accounts"], 2)
        self.assertGreaterEqual(js["data"]["transactions"], 4)

        st, js = admin.get("/api/admin/customers?q=Banking")
        self.assertEqual(st, 200)
        self.assertGreaterEqual(js["data"]["total"], 1)

        st, js = admin.put(f"/api/admin/accounts/{current['id']}/status",
                           {"status": "blocked"})
        self.assertEqual(st, 200)
        self.assertEqual(js["data"]["account"]["status"], "blocked")

        st, js = admin.put(f"/api/admin/accounts/{current['id']}/status",
                           {"status": "active"})
        self.assertEqual(st, 200)

        st, js = admin.get("/api/admin/transactions?pageSize=20")
        self.assertEqual(st, 200)
        self.assertGreaterEqual(js["data"]["total"], 4)


if __name__ == "__main__":
    unittest.main()
