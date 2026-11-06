$ErrorActionPreference = 'Stop'
Push-Location $PSScriptRoot
try {
    python generate.py
    if ($LASTEXITCODE -ne 0) { throw 'Generation failed' }
    New-Item -ItemType Directory -Force -Path build,../give | Out-Null
    Copy-Item -LiteralPath player_README.md -Destination build/README.md -Force
    gcc -std=c11 -O2 -Wall -Wextra -Werror -static -s -mwindows gui.c -o build/last_turn_gui.exe -lgdi32 -luser32
    if ($LASTEXITCODE -ne 0) { throw 'GUI compilation failed' }
    python verify.py build/last_turn_gui.exe
    if ($LASTEXITCODE -ne 0) { throw 'Verification failed' }
    python verify_gui.py build/last_turn_gui.exe
    if ($LASTEXITCODE -ne 0) { throw 'GUI verification failed' }
    Compress-Archive -Path build/last_turn_gui.exe -DestinationPath ../give/last_turn_players.zip -Force
} finally {
    Pop-Location
}
