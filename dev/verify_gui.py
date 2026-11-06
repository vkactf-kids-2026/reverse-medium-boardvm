"""Windows UI smoke test via real window messages; no test backdoors in the app."""
import ctypes as c
from ctypes import wintypes as w
from pathlib import Path
import subprocess
import time
import sys
import base64
import struct
import zlib
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'solution'))
from solve import solve

u = c.WinDLL('user32', use_last_error=True)
u.FindWindowW.argtypes = [w.LPCWSTR, w.LPCWSTR]
u.FindWindowW.restype = w.HWND
u.GetDlgItem.argtypes = [w.HWND, c.c_int]
u.GetDlgItem.restype = w.HWND
u.SendMessageW.argtypes = [w.HWND, w.UINT, w.WPARAM, w.LPARAM]
u.SendMessageW.restype = c.c_ssize_t
u.SetWindowTextW.argtypes = [w.HWND, w.LPCWSTR]
u.GetWindowTextW.argtypes = [w.HWND, w.LPWSTR, c.c_int]
u.PostMessageW.argtypes = [w.HWND, w.UINT, w.WPARAM, w.LPARAM]

binary = Path(sys.argv[1]).resolve()
moves, flag = solve(binary)
data = binary.read_bytes()
for enc in ('utf-8', 'utf-16le', 'utf-16be', 'utf-32le', 'utf-32be'):
    assert flag.encode(enc) not in data
for value in (flag.encode()[::-1], flag.encode().hex().encode(), base64.b64encode(flag.encode())):
    assert value not in data
assert b'9f42c7a6d18e30b5' not in data
assert not u.FindWindowW('LastTurnBoardWindow', None), 'Close the GUI before running verification'
startup = subprocess.STARTUPINFO()
startup.dwFlags = subprocess.STARTF_USESHOWWINDOW
startup.wShowWindow = 0
process = subprocess.Popen([str(binary)], startupinfo=startup)
hwnd = None
try:
    for _ in range(100):
        hwnd = u.FindWindowW('LastTurnBoardWindow', None)
        if hwnd:
            break
        assert process.poll() is None, 'GUI exited during startup'
        time.sleep(.05)
    assert hwnd, 'GUI did not create a window'
    edit, result = u.GetDlgItem(hwnd, 103), u.GetDlgItem(hwnd, 104)
    play, reset = u.GetDlgItem(hwnd, 101), u.GetDlgItem(hwnd, 102)
    assert all((edit, result, play, reset))
    if '--preview' in sys.argv:
        u.ShowWindow.argtypes = [w.HWND, c.c_int]
        u.UpdateWindow.argtypes = [w.HWND]
        u.ShowWindow(hwnd, 4)
        u.UpdateWindow(hwnd)
        time.sleep(.2)
        g = c.WinDLL('gdi32')
        u.GetWindowRect.argtypes = [w.HWND, c.POINTER(w.RECT)]
        u.GetDC.argtypes = [w.HWND]; u.GetDC.restype = w.HDC
        u.ReleaseDC.argtypes = [w.HWND, w.HDC]
        u.PrintWindow.argtypes = [w.HWND, w.HDC, w.UINT]
        g.CreateCompatibleDC.argtypes = [w.HDC]; g.CreateCompatibleDC.restype = w.HDC
        g.CreateCompatibleBitmap.argtypes = [w.HDC, c.c_int, c.c_int]; g.CreateCompatibleBitmap.restype = w.HBITMAP
        g.SelectObject.argtypes = [w.HDC, w.HANDLE]; g.SelectObject.restype = w.HANDLE
        g.GetDIBits.argtypes = [w.HDC, w.HBITMAP, w.UINT, w.UINT, c.c_void_p, c.c_void_p, w.UINT]
        g.DeleteObject.argtypes = [w.HANDLE]; g.DeleteDC.argtypes = [w.HDC]
        rect = w.RECT(); assert u.GetWindowRect(hwnd, c.byref(rect))
        width, height = rect.right-rect.left, rect.bottom-rect.top
        screen = u.GetDC(None); dc = g.CreateCompatibleDC(screen)
        bitmap = g.CreateCompatibleBitmap(screen, width, height)
        old = g.SelectObject(dc, bitmap)
        try:
            assert u.PrintWindow(hwnd, dc, 2)
            g.SelectObject(dc, old)
            info = c.create_string_buffer(struct.pack('<IiiHHIIiiII', 40, width, -height, 1, 32, 0, width*height*4, 0, 0, 0, 0))
            pixels = c.create_string_buffer(width*height*4)
            assert g.GetDIBits(dc, bitmap, 0, height, pixels, info, 0) == height
            bgr = pixels.raw
            rgb = bytearray()
            for y in range(height):
                rgb.append(0)
                for x in range(width):
                    offset = (y*width+x)*4
                    rgb.extend((bgr[offset+2], bgr[offset+1], bgr[offset]))
            def chunk(kind, payload):
                return struct.pack('>I', len(payload))+kind+payload+struct.pack('>I', zlib.crc32(kind+payload))
            png = b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR', struct.pack('>IIBBBBB',width,height,8,2,0,0,0))
            png += chunk(b'IDAT',zlib.compress(rgb))+chunk(b'IEND',b'')
            Path(__file__).with_name('preview.png').write_bytes(png)
        finally:
            g.SelectObject(dc, old); g.DeleteObject(bitmap); g.DeleteDC(dc); u.ReleaseDC(None, screen)

    def get(control):
        buf = c.create_unicode_buffer(1024)
        u.SendMessageW(control, 0x0D, len(buf), c.addressof(buf))
        return buf.value

    def click(control):
        u.SendMessageW(control, 0xF5, 0, 0)  # BM_CLICK

    def set_text(control, value):
        buf = c.create_unicode_buffer(value)
        u.SendMessageW(control, 0xB1, 0, -1)  # EM_SETSEL: select all
        u.SendMessageW(control, 0xC2, 1, c.addressof(buf))  # EM_REPLACESEL

    assert get(result) == ''
    # Click A1, then click it again; the selection and its text must agree.
    u.SendMessageW(hwnd, 0x201, 1, (280 << 16) | 75)
    assert get(edit) == 'A1', repr(get(edit))
    u.SendMessageW(hwnd, 0x201, 1, (280 << 16) | 75)
    assert get(edit) == ''
    for line in ('A1', 'I9', 'А1', 'A1B2', ''):
        set_text(edit, line)
        click(play)
        assert get(result) == '', line
    set_text(edit, moves)
    click(play)
    assert get(result) == flag, repr(get(result))
    # Editing a successful answer must immediately clear the old prize.
    set_text(edit, 'A1')
    assert get(result) == ''
    set_text(edit, moves.lower() + ' A1 A1')
    click(play)
    assert get(result) == flag
    click(reset)
    assert get(edit) == get(result) == ''
    print('PASS: GUI startup, cell toggles, input validation, winning answer, edits, reset')
    print('PASS: reference solver reads GUI binary; no plaintext or simply encoded flag')
finally:
    if hwnd:
        u.PostMessageW(hwnd, 0x10, 0, 0)
    try:
        process.wait(timeout=5)
    except subprocess.TimeoutExpired:
        process.kill()
        process.wait()
