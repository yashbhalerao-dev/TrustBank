param(
    [string]$BaseUrl = "http://localhost:18080"
)

$ErrorActionPreference = "Stop"
$demoPassword = "DemoPass123"
$suffix = [Guid]::NewGuid().ToString("N").Substring(0, 8)

function Invoke-TrustBankApi {
    param(
        [Microsoft.PowerShell.Commands.WebRequestSession]$Session,
        [string]$Path,
        [string]$Method = "GET",
        [hashtable]$Body,
        [string]$CsrfToken
    )

    $headers = @{}
    if ($CsrfToken) {
        $headers["X-CSRF-Token"] = $CsrfToken
    }
    $params = @{
        Uri = "$BaseUrl$Path"
        Method = $Method
        WebSession = $Session
        Headers = $headers
        TimeoutSec = 20
    }
    if ($null -ne $Body) {
        $params["ContentType"] = "application/json"
        $params["Body"] = ($Body | ConvertTo-Json -Compress)
    }
    return Invoke-RestMethod @params
}

function New-DemoCustomer {
    param([string]$Name, [string]$Email)

    $session = New-Object Microsoft.PowerShell.Commands.WebRequestSession
    $null = Invoke-TrustBankApi -Session $session -Path "/api/auth/register" -Method "POST" -Body @{
        fullName = $Name
        email = $Email
        phone = "9876543210"
        password = $demoPassword
    }
    $login = Invoke-TrustBankApi -Session $session -Path "/api/auth/login" -Method "POST" -Body @{
        email = $Email
        password = $demoPassword
    }
    return @{
        Session = $session
        Csrf = $login.data.csrfToken
        Email = $Email
        Name = $Name
    }
}

function New-DemoAccount {
    param($Customer, [string]$Type, [string]$OpeningDeposit)

    $created = Invoke-TrustBankApi -Session $Customer.Session -Path "/api/customer/accounts" -Method "POST" -CsrfToken $Customer.Csrf -Body @{
        accountType = $Type
    }
    $account = $created.data.account
    $null = Invoke-TrustBankApi -Session $Customer.Session -Path "/api/customer/accounts/$($account.id)/deposit" -Method "POST" -CsrfToken $Customer.Csrf -Body @{
        amount = $OpeningDeposit
        description = "Demo opening deposit"
    }
    return $account
}

$health = Invoke-RestMethod -Uri "$BaseUrl/api/health" -TimeoutSec 5
if ($health.data.status -ne "ok") {
    throw "TrustBank health check failed."
}

$alice = New-DemoCustomer -Name "Demo Customer One" -Email "demo-one-$suffix@example.com"
$bob = New-DemoCustomer -Name "Demo Customer Two" -Email "demo-two-$suffix@example.com"

$aliceSavings = New-DemoAccount -Customer $alice -Type "savings" -OpeningDeposit "25000.00"
$aliceCurrent = New-DemoAccount -Customer $alice -Type "current" -OpeningDeposit "5000.00"
$bobSavings = New-DemoAccount -Customer $bob -Type "savings" -OpeningDeposit "12000.00"
$bobCurrent = New-DemoAccount -Customer $bob -Type "current" -OpeningDeposit "5000.00"

$transfer = Invoke-TrustBankApi -Session $alice.Session -Path "/api/customer/transfer" -Method "POST" -CsrfToken $alice.Csrf -Body @{
    fromAccountId = $aliceSavings.id
    toAccountNumber = $bobSavings.accountNumber
    amount = "1500.00"
    description = "Demo transfer"
}

Write-Host ""
Write-Host "Demo records created successfully at $BaseUrl"
Write-Host "Password for both demo customers: $demoPassword"
Write-Host ""
Write-Host "$($alice.Name): $($alice.Email)"
Write-Host "  Savings: $($aliceSavings.accountNumber) (Rs. 23,500.00 after transfer)"
Write-Host "  Current: $($aliceCurrent.accountNumber) (Rs. 5,000.00)"
Write-Host ""
Write-Host "$($bob.Name): $($bob.Email)"
Write-Host "  Savings: $($bobSavings.accountNumber) (Rs. 13,500.00 after transfer)"
Write-Host "  Current: $($bobCurrent.accountNumber) (Rs. 5,000.00)"
Write-Host ""
Write-Host "Transfer reference: $($transfer.data.reference)"
Write-Host "Sign in at $BaseUrl/#customer-login"
