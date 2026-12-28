$ErrorActionPreference = 'Stop'
Push-Location (Join-Path $PSScriptRoot '..')
try {
    New-Item -ItemType Directory -Force -Path build/checks | Out-Null
    foreach ($name in 'fifo','lru','lfu','ttl','experiment','stress') {
        $exe = "./build/checks/${name}_test.exe"
        g++ -std=c++17 -pthread -O2 -Wall -Wextra -pedantic -Iinclude "tests/${name}_test.cpp" -o $exe
        if ($LASTEXITCODE) { throw "Compilation failed for $name" }
        & $exe
        if ($LASTEXITCODE) { throw "Tests failed for $name" }
    }
} finally {
    Pop-Location
}
