# Jalankan dari folder ini setelah Git terpasang:
#   powershell -ExecutionPolicy Bypass -File .\init-git.ps1
Set-Location $PSScriptRoot

git init
git branch -M main
git add .
git commit -m "Initial commit: kalkulator pengenceran (HTML + C++)"

Write-Host ""
Write-Host "Selanjutnya:"
Write-Host "1. Buka https://github.com/new dan buat repository BARU (kosong)."
Write-Host "2. Di PowerShell folder ini, jalankan:"
Write-Host "   git remote add origin https://github.com/USERNAME/NAMA-REPO.git"
Write-Host "   git push -u origin main"
