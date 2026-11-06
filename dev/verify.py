"""Audit GUI binary leaks and the shared VM/decryption implementation."""
from pathlib import Path
import subprocess
import sys
import base64
import re
import tempfile
import hashlib
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'solution'))
from solve import solve

binary = Path(sys.argv[1]).resolve()
moves, flag = solve(binary)
assert flag == 'vka{last_turn_9f42c7a6d18e30b5}'
data = binary.read_bytes()
for encoding in ('utf-8', 'utf-16le', 'utf-16be', 'utf-32le', 'utf-32be'):
    assert flag.encode(encoding) not in data, f'Flag leaked as {encoding}'
for value in (flag.encode()[::-1], flag.encode().hex().encode(),
              flag.encode().hex().upper().encode(), base64.b64encode(flag.encode())):
    assert value not in data, 'Trivially encoded flag leaked'
assert not re.search(rb'(?:vka|flag)\{[^\r\n}]{1,128}\}', data), 'Flag string found'
assert b'9f42c7a6d18e30b5' not in data, 'Flag suffix leaked'
print('PASS: no plaintext, wide, reversed, hex, base64 flag or suffix')

root = Path(__file__).resolve().parent
with tempfile.TemporaryDirectory(prefix='last-turn-audit-') as tmp:
    # Temporary test harness; never included in the player archive.
    source = Path(tmp) / 'core_check.c'
    executable = Path(tmp) / 'core_check.exe'
    source.write_text('''#include <stdio.h>
#include "last_turn.c"
int main(int argc, char **argv) {
    if (argc == 1) {
        unsigned char input[201], digest[32];
        for (unsigned i=0; i<201; ++i) input[i]=(unsigned char)i;
        for (unsigned n=0; n<=201; ++n) {
            sha256(input,n,digest);
            for (unsigned j=0; j<32; ++j) printf("%02x", digest[j]);
        }
        return 0;
    }
    uint64_t board, played;
    if (!parse_turn(argv[1], &board, &played)) return 1;
    char flag[65536];
    decrypt_flag(played, flag);
    unsigned length=u16(cartridge+14);
    for (unsigned i=0; i<length; ++i) printf("%02x", (unsigned char)flag[i]);
    return 0;
}
''', encoding='utf-8')
    subprocess.run(['gcc', '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror',
                    '-I', str(root), str(source), '-o', str(executable)], check=True)
    actual = subprocess.run([str(executable)], capture_output=True, check=True).stdout
    expected = ''.join(hashlib.sha256(bytes(range(201))[:n]).hexdigest() for n in range(202)).encode()
    assert actual == expected, 'C SHA-256 differs from hashlib'
    print('PASS: C SHA-256 matches hashlib for input lengths 0..201')

    def decrypt(line):
        result = subprocess.run([str(executable), line], capture_output=True, check=True, timeout=5)
        return bytes.fromhex(result.stdout.decode())

    for line in (moves, moves.lower(), moves+' A1 A1'):
        assert decrypt(line) == flag.encode()
    winning = set(moves.split())
    cases = ['', 'A1', ' '.join(f'{chr(65+i%8)}{i//8+1}' for i in range(64))]
    for i in range(64):
        card = f'{chr(65+i%8)}{i//8+1}'
        cases.append(' '.join(sorted(winning ^ {card})))
    for line in cases:
        assert flag.encode() not in decrypt(line), 'Wrong card mask revealed flag'
    print(f'PASS: direct decryption without board check does not reveal flag for {len(cases)} wrong masks')
