"""Presses keys in a program while Narrator runs, and writes down what Narrator says after each of them.

    python measure.py --runs 5 --out results.json --keys left,left,ctrl+left  "good=..\\repro\\bin\\field.exe"  "null=..\\repro\\bin\\field-breakable.exe children-null"

Only the standard library, only Windows. Narrator+Ctrl+X copies what Narrator said last, and no other
program may read its windows. So this asks for the last phrase after every key. It needs the keyboard and
the foreground, English Narrator, and Insert as a Narrator key (the default). The clipboard's text and
pictures come back afterwards.
"""
import argparse, ctypes, json, os, shlex, subprocess, sys, time
from ctypes import wintypes as t

user, kernel = ctypes.windll.user32, ctypes.windll.kernel32
user.SetProcessDpiAwarenessContext(ctypes.c_void_p(-4))
for f, r, a in ((user.GetClipboardData, ctypes.c_void_p, [t.UINT]), (user.SetClipboardData, ctypes.c_void_p, [t.UINT, ctypes.c_void_p]),
                (kernel.GlobalLock, ctypes.c_void_p, [ctypes.c_void_p]), (kernel.GlobalUnlock, t.BOOL, [ctypes.c_void_p]),
                (kernel.GlobalSize, ctypes.c_size_t, [ctypes.c_void_p]), (kernel.GlobalAlloc, ctypes.c_void_p, [t.UINT, ctypes.c_size_t]),
                (user.FindWindowW, t.HWND, [t.LPCWSTR, t.LPCWSTR]), (user.PostMessageW, t.BOOL, [t.HWND, t.UINT, t.WPARAM, t.LPARAM])):
    f.restype, f.argtypes = r, a

# --- keys

class KeyInput(ctypes.Structure):
    _fields_ = [("vk", t.WORD), ("scan", t.WORD), ("flags", t.DWORD), ("time", t.DWORD), ("extra", ctypes.c_void_p)]
class Either(ctypes.Union):
    _fields_ = [("key", KeyInput), ("size", ctypes.c_byte * 32)]
class Input(ctypes.Structure):
    _fields_ = [("type", t.DWORD), ("u", Either)]

CODES = dict(insert=0x2D, ctrl=0xA2, alt=0xA4, shift=0xA0, win=0x5B, enter=0x0D, tab=0x09, space=0x20, left=0x25, up=0x26, right=0x27,
             down=0x28, home=0x24, end=0x23, backspace=0x08, escape=0x1B, **{c: ord(c.upper()) for c in "abcdefghijklmnopqrstuvwxyz0123456789"})
EXTENDED = {"insert", "left", "up", "right", "down", "home", "end", "win"}

def one(key, up):
    i = Input(type=1)
    i.u.key = KeyInput(CODES[key], user.MapVirtualKeyW(CODES[key], 0), (key in EXTENDED) | (2 if up else 0), 0, None)
    user.SendInput(1, ctypes.byref(i), ctypes.sizeof(Input))
    time.sleep(.02)

def press(chord):
    keys = chord.split("+")
    for k in keys: one(k, False)
    for k in reversed(keys): one(k, True)

# --- the clipboard

def with_clipboard(do):
    for _ in range(100):
        if user.OpenClipboard(None):
            try: return do()
            finally: user.CloseClipboard()
        time.sleep(.02)
    raise RuntimeError("another program holds the clipboard")

def content(format):
    h = user.GetClipboardData(format)
    p = kernel.GlobalLock(h) if h else None
    if not p: return None
    b = ctypes.string_at(p, kernel.GlobalSize(h))
    kernel.GlobalUnlock(h)
    return b

def save():
    def do():
        all, f = [], user.EnumClipboardFormats(0)
        while f:
            if f not in (2, 3, 9, 14) and not 0x80 <= f <= 0x8E:  # those are GDI objects, made from the others
                b = content(f)
                if b is not None: all.append((f, b))
            f = user.EnumClipboardFormats(f)
        return all
    return with_clipboard(do)

def restore(all):
    def do():
        user.EmptyClipboard()
        for f, b in all:
            h = kernel.GlobalAlloc(2, len(b))
            ctypes.memmove(kernel.GlobalLock(h), b, len(b))
            kernel.GlobalUnlock(h)
            user.SetClipboardData(f, h)
    with_clipboard(do)

# --- Narrator

def narrator_runs():
    return b"Narrator.exe" in subprocess.run(["tasklist", "/fi", "imagename eq Narrator.exe"], capture_output=True).stdout

def bring_forward(window):
    user.keybd_event(0xE8, 0, 0, 0); user.keybd_event(0xE8, 0, 2, 0)  # Windows lets only those switch who had the last input
    user.SetForegroundWindow(window)
    time.sleep(.3)

marker = None  # "Copied last phrase to clipboard": Narrator says that itself after every question

def ask():
    before = user.GetClipboardSequenceNumber()
    press("insert+ctrl+x")
    end = time.time() + 1.5
    while time.time() < end:
        if user.GetClipboardSequenceNumber() != before:
            time.sleep(.04)
            b = with_clipboard(lambda: content(13)) or b""
            return [l.strip() for l in b.decode("utf-16-le", "replace").split("\0")[0].replace("\r", "").split("\n") if l.strip()]
        time.sleep(.01)
    return []

def said():
    """What Narrator has said since the last question. '' if it said nothing."""
    return " ".join(l for l in ask() if l != marker)

def start():
    global marker
    if narrator_runs(): sys.exit("Narrator is running already. Ctrl+Win+Enter ends it.")
    os.startfile("Narrator.exe")
    end, own = time.time() + 9, None
    while time.time() < end:  # its own window comes to the front whenever it is ready
        time.sleep(.1)
        own = user.FindWindowW("ApplicationFrameWindow", "Narrator")
        if own and user.GetForegroundWindow() == own: break
    time.sleep(1.2)
    if own: user.PostMessageW(own, 0x112, 0xF020, 0)
    time.sleep(.8)
    was = None
    for _ in range(8):  # asked twice in a row, it can only answer with that sentence
        a = ask(); time.sleep(.7)
        if a and len(a) == 1 and a == was: marker = a[0]; return
        was = a
    raise RuntimeError("Narrator does not answer")

def stop():
    for _ in range(3):
        if not narrator_runs(): return
        bring_forward(user.FindWindowW("Shell_TrayWnd", None))
        press("ctrl+win+enter"); time.sleep(1.2)
    print("Narrator is still running. Ctrl+Win+Enter ends it.")

# --- one program

def window_of(pid):
    found = []
    @ctypes.WINFUNCTYPE(t.BOOL, t.HWND, t.LPARAM)
    def each(w, _):
        p = t.DWORD(); user.GetWindowThreadProcessId(w, ctypes.byref(p))
        if p.value == pid and user.IsWindowVisible(w) and user.GetWindowTextLengthW(w): found.append(w)
        return True
    user.EnumWindows(each, 0)
    return found[0] if found else None

def settle(quiet=.5, most=4):
    """Collects what is said until nothing new comes."""
    all, last = [], time.time()
    end = last + most
    while time.time() < end and time.time() - last < quiet:
        time.sleep(.2)
        s = said()
        if s: all.append(s); last = time.time()
    return " | ".join(all)

def run(command, keys, wait):
    p = subprocess.Popen(command, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    try:
        end, w = time.time() + 6, None
        while time.time() < end and not (w and user.GetForegroundWindow() == w):
            time.sleep(.03); w = window_of(p.pid)
        if not w: return None
        if user.GetForegroundWindow() != w: bring_forward(w)
        time.sleep(.6)
        first = settle()
        title = ctypes.create_unicode_buffer(200); user.GetWindowTextW(w, title, 200)
        out = [["(opened)", first[first.rfind(title.value):] if title.value in first else ""]]  # what came before was about another window
        for k in keys:
            if user.GetForegroundWindow() != w: return None  # those keys are not for anybody else
            press(k)
            heard = []
            for i in range(3):  # silent is what says nothing for a second and more
                time.sleep(wait)
                s = said()
                if s: heard.append(s)
                if heard and not (k == "ctrl+a" and len(heard) < 2): break  # it says the letter A first
            out.append([k, " ".join(heard)])
        return out
    finally:
        p.kill(); p.wait(); time.sleep(.2)

if __name__ == "__main__":
    a = argparse.ArgumentParser()
    a.add_argument("cases", nargs="+"); a.add_argument("--runs", type=int, default=3); a.add_argument("--keys", default="left,left,ctrl+left,home,right,shift+right,ctrl+a")
    a.add_argument("--wait", type=float, default=.45); a.add_argument("--out"); a.add_argument("--most", type=float, default=100, help="seconds, after which no new run begins")
    a = a.parse_args(); begun = time.time()
    cases = [c.split("=", 1) for c in a.cases]; keys = a.keys.split(","); all = {n: [] for n, _ in cases}
    kept = save()
    try:
        start()
        for _ in range(a.runs):
            for name, command in cases:  # taking turns, so that nothing depends on the order
                if time.time() - begun > a.most: continue
                all[name].append(run(shlex.split(command, posix=False) if not command.startswith("[") else json.loads(command), keys, a.wait))
    finally:
        stop(); restore(kept)
    for name, runs in all.items():
        print(name)
        for r in runs: print("   ", "?" if r is None else "  ".join(f"{k}: {s or '-'}" for k, s in r))
    if a.out: json.dump({"windows": sys.getwindowsversion().build, "cases": dict(cases), "keys": keys, "runs": all}, open(a.out, "w", encoding="utf-8"), indent=1, ensure_ascii=False)
