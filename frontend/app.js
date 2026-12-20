const app = document.getElementById("app");
const nav = document.getElementById("mainNav");
let state = { role: null, csrf: null, user: null, accounts: [] };

async function api(path, options = {}) {
  const method = options.method || "GET";
  const headers = Object.assign({"Content-Type":"application/json"}, options.headers || {});
  if (state.csrf && method !== "GET") headers["X-CSRF-Token"] = state.csrf;
  const response = await fetch(path, Object.assign({method, headers, credentials:"same-origin"}, options.body ? {body:options.body} : {}));
  const type = response.headers.get("content-type") || "";
  if (!type.includes("application/json")) return {ok:response.ok,response};
  const json = await response.json();
  if (!response.ok) throw {status:response.status,code:json.error?.code,message:json.error?.message||"Request failed"};
  return json.data;
}
function toast(message, error=false) {
  const el=document.getElementById("toast");el.textContent=message;el.className="toast show"+(error?" error":"");
  clearTimeout(toast.timer);toast.timer=setTimeout(()=>el.className="toast",3200);
}
function money(paise) { return "Rs. " + (paise/100).toLocaleString("en-IN",{minimumFractionDigits:2,maximumFractionDigits:2}); }
function escapeHtml(v="") { const d=document.createElement("div");d.textContent=v;return d.innerHTML; }
function navLinks() {
  if (state.role==="customer") nav.innerHTML=`
    <a href="#dashboard">Dashboard</a><a href="#accounts">Accounts</a><a href="#transactions">Transactions</a><a href="#profile">Profile</a><button id="logoutBtn">Logout</button>`;
  else if (state.role==="admin") nav.innerHTML=`
    <a href="#admin">Dashboard</a><a href="#admin-customers">Customers</a><a href="#admin-accounts">Accounts</a><a href="#admin-transactions">Transactions</a><button id="logoutBtn">Logout</button>`;
  else nav.innerHTML=`<a href="#about">About</a><a href="#customer-login">Customer login</a><a class="cta" href="#admin-login">Admin login</a>`;
  document.getElementById("logoutBtn")?.addEventListener("click", logout);
}
async function refreshMe() {
  try {
    const d=await api("/api/auth/me");
    state.role=d.role;state.user=d.user;state.csrf=d.csrfToken;
  } catch (_) {
    state.role=null;state.user=null;state.csrf=null;
  }
  navLinks();
}
async function logout() {
  try { await api("/api/auth/logout",{method:"POST",body:"{}"}); } catch(_) {}
  state={role:null,csrf:null,user:null,accounts:[]};navLinks();location.hash="#landing";toast("Signed out");
}
function landing() {
  app.innerHTML=`<section class="hero">
    <div><span class="eyebrow">NeuroSquad · Digital banking</span><h1>Banking that moves with you.</h1>
    <p>Open accounts, move money, review transactions and manage your financial day—all in one secure academic banking workspace.</p>
    <div class="actions"><a class="btn btn-primary" href="#customer-register">Open an account</a><a class="btn" href="#customer-login">Customer login</a></div></div>
    <div class="visual"><div class="orb"></div><div class="visual-card"><span class="label">Available balance</span><div class="money-big" id="landingBalance">Rs. 0.00</div><p class="muted">Safe, simple, private.</p></div></div>
  </section>`;
  if (state.role==="customer") document.getElementById("landingBalance").textContent="Signed in";
}
function authPage(admin=false, register=false) {
  app.innerHTML=`<section class="auth-page"><form class="card" id="authForm">
    <span class="eyebrow">${admin?"Administration":"Customer account"}</span><h2>${register?"Create your profile":admin?"Admin sign in":"Welcome back"}</h2>
    ${register?`<div class="field"><label>Full name</label><input name="fullName" required minlength="2"></div><div class="field"><label>Phone</label><input name="phone" inputmode="tel"></div>`:""}
    <div class="field"><label>Email</label><input name="email" type="email" required></div>
    <div class="field"><label>Password</label><input name="password" type="password" required></div>
    <button class="btn ${admin?"btn-purple":"btn-primary"}" type="submit">${register?"Create account":admin?"Sign in to admin":"Sign in"}</button>
    ${!admin?`<p class="muted">${register?'Already registered?':'New to TrustBank?'} <a href="#${register?"customer-login":"customer-register"}"><strong>${register?"Sign in":"Create an account"}</strong></a></p>`:""}
  </form></section>`;
  document.getElementById("authForm").onsubmit=async e=>{
    e.preventDefault();const fd=new FormData(e.target);const body=Object.fromEntries(fd.entries());
    try{
      if(register){await api("/api/auth/register",{method:"POST",body:JSON.stringify(body)});toast("Registration complete");location.hash="#customer-login";return;}
      const d=await api(admin?"/api/admin/login":"/api/auth/login",{method:"POST",body:JSON.stringify(body)});
      state.role=d.role;state.user=d.user;state.csrf=d.csrfToken;navLinks();location.hash=admin?"#admin":"#dashboard";toast("Signed in");
    }catch(err){toast(err.message,true);}
  };
}
async function dashboard() {
  app.innerHTML=`<div class="loading">Loading dashboard…</div>`;
  try{
    const [accountsRes,txRes]=await Promise.all([api("/api/customer/accounts"),api("/api/customer/transactions?pageSize=5")]);
    state.accounts=accountsRes.accounts||[];const balance=state.accounts.reduce((n,a)=>n+a.balance,0);
    app.innerHTML=`<section class="shell"><div class="toolbar"><div><span class="eyebrow">Overview</span><h2>Good to see you, ${escapeHtml(state.user.fullName.split(" ")[0])}</h2></div><button class="btn btn-primary" id="openAccount">Open account</button></div>
      <div class="grid grid-3"><div class="stat"><span class="label">Total balance</span><strong>${money(balance)}</strong></div><div class="stat"><span class="label">Accounts</span><strong>${state.accounts.length}</strong></div><div class="stat"><span class="label">Recent activity</span><strong>${txRes.total}</strong></div></div>
      <div class="toolbar" style="margin-top:28px"><h2>Your accounts</h2><a class="btn" href="#accounts">View all</a></div>
      <div class="grid grid-3">${state.accounts.length?state.accounts.map(accountCard).join(""):`<div class="empty card">No accounts yet. Open your first account.</div>`}</div>
      <div class="card" style="margin-top:18px"><div class="toolbar"><h3>Recent transactions</h3><a class="muted" href="#transactions">View history</a></div>${transactionTable(txRes.items)}</div></section>`;
    document.getElementById("openAccount").onclick=openAccountModal;
  }catch(err){showError(err);}
}
function accountCard(a) {
  return `<article class="account-card card"><div><div class="toolbar"><span class="eyebrow">${a.accountType}</span><span class="badge ${a.status}">${a.status}</span></div><div class="money-big">${money(a.balance)}</div></div><div><div class="number">${a.maskedNumber}</div><div class="actions"><button class="btn" onclick="openMoneyModal(${a.id},'deposit')">Deposit</button><button class="btn" onclick="openMoneyModal(${a.id},'withdraw')">Withdraw</button></div></div></article>`;
}
async function accountsPage() {
  app.innerHTML=`<div class="loading">Loading accounts…</div>`;
  try{
    const d=await api("/api/customer/accounts");state.accounts=d.accounts||[];
    app.innerHTML=`<section class="shell"><div class="toolbar"><h2>Accounts</h2><div class="actions"><button class="btn" id="transferBtn">Transfer</button><button class="btn btn-primary" id="openAccount">Open account</button></div></div><div class="grid grid-3">${state.accounts.length?state.accounts.map(accountCard).join(""):`<div class="empty card">No accounts yet.</div>`}</div></section>`;
    document.getElementById("openAccount").onclick=openAccountModal;
    document.getElementById("transferBtn").onclick=transferModal;
  }catch(err){showError(err);}
}
function openAccountModal(){
  modal(`<h2>Open a bank account</h2><form id="openForm"><div class="field"><label>Account type</label><select name="accountType"><option value="savings">Savings</option><option value="current">Current</option></select></div><button class="btn btn-primary" type="submit">Create account</button></form>`);
  document.getElementById("openForm").onsubmit=async e=>{e.preventDefault();try{await api("/api/customer/accounts",{method:"POST",body:JSON.stringify(Object.fromEntries(new FormData(e.target).entries()))});closeModal();toast("Account created");location.hash="#accounts";await accountsPage();}catch(err){toast(err.message,true);}};
}
window.openMoneyModal=(id,type)=>{
  modal(`<h2>${type==="deposit"?"Deposit money":"Withdraw money"}</h2><form id="moneyForm"><div class="field"><label>Amount (Rs.)</label><input name="amount" required placeholder="100.00"></div><div class="field"><label>Note</label><input name="description" placeholder="Optional"></div><button class="btn ${type==="deposit"?"btn-primary":"btn-purple"}" type="submit">${type==="deposit"?"Deposit":"Withdraw"}</button></form>`);
  document.getElementById("moneyForm").onsubmit=async e=>{e.preventDefault();try{await api(`/api/customer/accounts/${id}/${type}`,{method:"POST",body:JSON.stringify(Object.fromEntries(new FormData(e.target).entries()))});closeModal();toast(type==="deposit"?"Deposit successful":"Withdrawal successful");await (location.hash==="#dashboard"?dashboard():accountsPage());}catch(err){toast(err.message,true);}};
};
function transferModal(){
  if(!state.accounts.length)return toast("Open an account first",true);
  modal(`<h2>Transfer money</h2><form id="transferForm"><div class="field"><label>From account</label><select name="fromAccountId">${state.accounts.map(a=>`<option value="${a.id}">${a.maskedNumber} — ${money(a.balance)}</option>`).join("")}</select></div><div class="field"><label>Destination account number</label><input name="toAccountNumber" required></div><div class="field"><label>Amount (Rs.)</label><input name="amount" required placeholder="100.00"></div><div class="field"><label>Note</label><input name="description"></div><button class="btn btn-primary" type="submit">Send money</button></form>`);
  document.getElementById("transferForm").onsubmit=async e=>{e.preventDefault();const body=Object.fromEntries(new FormData(e.target).entries());body.fromAccountId=Number(body.fromAccountId);try{const d=await api("/api/customer/transfer",{method:"POST",body:JSON.stringify(body)});closeModal();toast("Transfer complete · "+d.reference);await accountsPage();}catch(err){toast(err.message,true);}};
}
function transactionTable(items){
  if(!items?.length)return `<div class="empty">No transactions yet</div>`;
  return `<div class="table-wrap"><table class="table"><thead><tr><th>Reference</th><th>Type</th><th>Amount</th><th>Balance after</th><th>Date</th></tr></thead><tbody>${items.map(t=>`<tr><td>${escapeHtml(t.reference)}</td><td>${t.type.replace("_"," ")}</td><td>${t.amountText}</td><td>${t.balanceAfterText}</td><td>${escapeHtml(t.createdAt.slice(0,10))}</td></tr>`).join("")}</tbody></table></div>`;
}
async function transactionsPage(){
  app.innerHTML=`<div class="loading">Loading transactions…</div>`;
  try{
    const d=await api("/api/customer/transactions?pageSize=100");
    app.innerHTML=`<section class="shell"><div class="toolbar"><div><span class="eyebrow">Statement</span><h2>Transactions</h2></div><a class="btn" href="/api/customer/transactions.csv" target="_blank">Download CSV</a></div><div class="card">${transactionTable(d.items)}</div></section>`;
  }catch(err){showError(err);}
}
async function profilePage(){
  app.innerHTML=`<section class="shell"><div class="grid grid-2"><form class="card" id="profileForm"><h2>Profile</h2><div class="field"><label>Full name</label><input name="fullName" value="${escapeHtml(state.user.fullName)}" required></div><div class="field"><label>Phone</label><input name="phone" value="${escapeHtml(state.user.phone||"")}"></div><button class="btn btn-primary">Save profile</button></form>
    <form class="card" id="passwordForm"><h2>Change password</h2><div class="field"><label>Current password</label><input name="currentPassword" type="password" required></div><div class="field"><label>New password</label><input name="newPassword" type="password" required></div><button class="btn btn-purple">Update password</button></form></div></section>`;
  document.getElementById("profileForm").onsubmit=async e=>{e.preventDefault();try{const d=await api("/api/customer/profile",{method:"PUT",body:JSON.stringify(Object.fromEntries(new FormData(e.target).entries()))});state.user=d.user;toast("Profile updated");}catch(err){toast(err.message,true);}};
  document.getElementById("passwordForm").onsubmit=async e=>{e.preventDefault();try{await api("/api/customer/change-password",{method:"POST",body:JSON.stringify(Object.fromEntries(new FormData(e.target).entries()))});e.target.reset();toast("Password changed");}catch(err){toast(err.message,true);}};
}
function aboutPage(){
  app.innerHTML=`<section class="shell"><span class="eyebrow">Team NeuroSquad</span><h1 style="font-size:64px;max-width:760px">Built as one team.</h1><p class="muted">TrustBank is a third-semester VIT Pune academic banking simulation.</p><div class="team"><article class="team-card bento"><strong>Lina</strong><p>Frontend &amp; User Experience</p></article><article class="team-card bento"><strong>Vaibhav</strong><p>Database &amp; Account Architecture</p></article><article class="team-card bento"><strong>Aarti</strong><p>Authentication &amp; Transaction Management</p></article><article class="team-card bento"><strong>Yash</strong><p>Backend Integration &amp; Administration</p></article></div></section>`;
}
async function adminDashboard(){
  app.innerHTML=`<div class="loading">Loading statistics…</div>`;
  try{const d=await api("/api/admin/stats");app.innerHTML=`<section class="shell"><span class="eyebrow">Administration</span><h2>Bank overview</h2><div class="grid grid-3"><div class="stat"><span class="label">Customers</span><strong>${d.customers}</strong></div><div class="stat"><span class="label">Accounts</span><strong>${d.accounts}</strong></div><div class="stat"><span class="label">Transactions</span><strong>${d.transactions}</strong></div><div class="stat"><span class="label">Total balance</span><strong>${money(d.totalBalance)}</strong></div><div class="stat"><span class="label">Deposits</span><strong>${money(d.totalDeposits)}</strong></div><div class="stat"><span class="label">Withdrawals</span><strong>${money(d.totalWithdrawals)}</strong></div></div></section>`;}catch(err){showError(err);}
}
async function adminCustomers(){
  app.innerHTML=`<div class="loading">Loading customers…</div>`;
  try{const d=await api("/api/admin/customers");app.innerHTML=`<section class="shell"><div class="toolbar"><h2>Customers</h2><div class="filters"><input id="customerSearch" placeholder="Search customers"><button class="btn" id="customerSearchBtn">Search</button></div></div><div class="card table-wrap"><table class="table"><thead><tr><th>Name</th><th>Email</th><th>Status</th><th>Action</th></tr></thead><tbody>${d.items.map(c=>`<tr><td>${escapeHtml(c.fullName)}</td><td>${escapeHtml(c.email)}</td><td><span class="badge ${c.status}">${c.status}</span></td><td><button class="btn" onclick="setCustomerStatus(${c.id},'${c.status==="active"?"disabled":"active"}')">${c.status==="active"?"Disable":"Activate"}</button></td></tr>`).join("")}</tbody></table></div></section>`;
  document.getElementById("customerSearchBtn").onclick=async()=>{const q=document.getElementById("customerSearch").value;const r=await api("/api/admin/customers?q="+encodeURIComponent(q));document.querySelector("tbody").innerHTML=r.items.map(c=>`<tr><td>${escapeHtml(c.fullName)}</td><td>${escapeHtml(c.email)}</td><td><span class="badge ${c.status}">${c.status}</span></td><td><button class="btn" onclick="setCustomerStatus(${c.id},'${c.status==="active"?"disabled":"active"}')">${c.status==="active"?"Disable":"Activate"}</button></td></tr>`).join("");};
  }catch(err){showError(err);}
}
window.setCustomerStatus=async(id,status)=>{try{await api(`/api/admin/customers/${id}/status`,{method:"PUT",body:JSON.stringify({status})});toast("Customer status updated");await adminCustomers();}catch(err){toast(err.message,true);}};
async function adminAccounts(){
  app.innerHTML=`<div class="loading">Loading accounts…</div>`;
  try{const d=await api("/api/admin/accounts");app.innerHTML=`<section class="shell"><div class="toolbar"><h2>Accounts</h2><div class="filters"><input id="accountSearch" placeholder="Account number"><button class="btn" id="accountSearchBtn">Search</button></div></div><div class="card table-wrap"><table class="table"><thead><tr><th>Number</th><th>Type</th><th>Balance</th><th>Status</th><th>Action</th></tr></thead><tbody>${d.items.map(a=>`<tr><td>${escapeHtml(a.maskedNumber)}</td><td>${a.accountType}</td><td>${a.balanceText}</td><td><span class="badge ${a.status}">${a.status}</span></td><td><button class="btn" onclick="setAccountStatus(${a.id},'${a.status==="active"?"blocked":"active"}')">${a.status==="active"?"Block":"Activate"}</button></td></tr>`).join("")}</tbody></table></div></section>`;
  document.getElementById("accountSearchBtn").onclick=async()=>{const q=document.getElementById("accountSearch").value;const r=await api("/api/admin/accounts?q="+encodeURIComponent(q));document.querySelector("tbody").innerHTML=r.items.map(a=>`<tr><td>${escapeHtml(a.maskedNumber)}</td><td>${a.accountType}</td><td>${a.balanceText}</td><td><span class="badge ${a.status}">${a.status}</span></td><td><button class="btn" onclick="setAccountStatus(${a.id},'${a.status==="active"?"blocked":"active"}')">${a.status==="active"?"Block":"Activate"}</button></td></tr>`).join("");};
  }catch(err){showError(err);}
}
window.setAccountStatus=async(id,status)=>{try{await api(`/api/admin/accounts/${id}/status`,{method:"PUT",body:JSON.stringify({status})});toast("Account status updated");await adminAccounts();}catch(err){toast(err.message,true);}};
async function adminTransactions(){
  app.innerHTML=`<div class="loading">Loading transactions…</div>`;
  try{const d=await api("/api/admin/transactions?pageSize=100");app.innerHTML=`<section class="shell"><div class="toolbar"><h2>Transaction monitoring</h2></div><div class="card">${adminTxTable(d.items)}</div></section>`;}catch(err){showError(err);}
}
function adminTxTable(items){return transactionTable(items)}
function modal(html){document.body.insertAdjacentHTML("beforeend",`<div class="modal-backdrop" id="modal"><div class="card modal">${html}<div class="actions"><button class="btn" onclick="closeModal()">Cancel</button></div></div></div>`);}
function closeModal(){document.getElementById("modal")?.remove();}
function showError(err){app.innerHTML=`<section class="shell"><div class="empty card"><h2>Unable to load</h2><p>${escapeHtml(err.message||"Please try again")}</p><button class="btn" onclick="router()">Retry</button></div></section>`;}
async function router(){
  await refreshMe();
  const route=(location.hash||"#landing").slice(1);
  const protectedCustomer=["dashboard","accounts","transactions","profile"];
  const protectedAdmin=["admin","admin-customers","admin-accounts","admin-transactions"];
  if(protectedCustomer.includes(route)&&state.role!=="customer"){location.hash="#customer-login";return;}
  if(protectedAdmin.includes(route)&&state.role!=="admin"){location.hash="#admin-login";return;}
  if(route==="landing")landing();
  else if(route==="about")aboutPage();
  else if(route==="customer-login")authPage(false,false);
  else if(route==="customer-register")authPage(false,true);
  else if(route==="admin-login")authPage(true,false);
  else if(route==="dashboard")dashboard();
  else if(route==="accounts")accountsPage();
  else if(route==="transactions")transactionsPage();
  else if(route==="profile")profilePage();
  else if(route==="admin")adminDashboard();
  else if(route==="admin-customers")adminCustomers();
  else if(route==="admin-accounts")adminAccounts();
  else if(route==="admin-transactions")adminTransactions();
  else landing();
}
window.addEventListener("hashchange",router);
if(!location.hash)location.hash="#landing";else router();
