"""Builds the patched G5.2 mhfo.dll from the player's own, original file.  Plain Python, standard library only; nothing of the game is included.

The original file is packed.  Each packed section starts with 8 header bytes:
  1. everything after them is RC4 encrypted, with MD5(those 8 bytes) as the key;
  2. the 8 bytes followed by the decrypted rest are one LZ77 stream with Huffman coded symbols (the ASPack family's format);
  3. in the code section the targets of CALL / JMP were made absolute before compression, which is undone afterwards.
The import table is then written back, the true raw / element / status changes are made, and the result is saved as an ordinary DLL."""
import hashlib, struct

STOCK_SHA = "8ead2e3cebc9131233cafa8bc210932c46d958d9cd3bbcfbf0aa04f134da37e1"      # the packed G5.2 mhfo.dll this works on
PATCHED_SHA = "6e2e352fc38e2261738ffab54b12b9cef3f6db81ca6661430c5cf75bde35f0ff"    # what it becomes

class PatchError(Exception): pass

# ---------------------------------------------------------------- 1. decryption
def rc4(key, data):
    S = list(range(256)); j = 0
    for i in range(256):
        j = (j + S[i] + key[i % len(key)]) & 255; S[i], S[j] = S[j], S[i]
    out = bytearray(data); i = j = 0
    for n in range(len(out)):
        i = (i + 1) & 255; a = S[i]; j = (j + a) & 255; b = S[j]; S[i] = b; S[j] = a
        out[n] ^= S[(a + b) & 255]
    return bytes(out)

# ---------------------------------------------------------------- 2. decompression
# match lengths: symbol of the length tree -> first value and number of extra bits
LEN_BASE = (0, 1, 2, 3, 4, 5, 6, 7, 8, 10, 12, 14, 16, 20, 24, 28, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224)
LEN_BITS = (0,) * 8 + tuple(n for n in range(1, 6) for _ in range(4))
# distances: extra bits of each of the 58 slots, and each slot's first value
DIST_BITS = (0, 0, 0, 0) + tuple(n for n in range(1, 17) for _ in range(2)) + (17,) * 14 + (18,) * 8
DIST_BASE = tuple(sum(1 << b for b in DIST_BITS[:i]) for i in range(len(DIST_BITS)))
N_MAIN, N_LEN, N_LOW, N_PRE = 0x2D1, 0x1C, 8, 19
N_ALL = N_MAIN + N_LEN + N_LOW

def huffman(lengths):
    """canonical code, codes compared as 24-bit numbers: (limit per length, index of the first symbol per length, symbols, fast table for <= 8 bits)"""
    count = [0] * 16
    for n in lengths: count[n] += 1
    count[0] = 0
    limit = [0] * 16; base = [0] * 16; table = bytearray(256); top = 0
    for n in range(1, 16):
        first = top >> 16
        top += count[n] << (24 - n)
        if top > 0x1000000: raise PatchError("damaged data (code table)")
        limit[n] = top; base[n] = base[n - 1] + count[n - 1]
        if n <= 8: table[first:top >> 16] = bytes([n]) * ((top >> 16) - first)
    if top != 0x1000000: raise PatchError("damaged data (code table)")
    symbols = [0] * len(lengths); nxt = base[:]
    for s, n in enumerate(lengths):
        if n: symbols[nxt[n]] = s; nxt[n] += 1
    return limit, base, symbols, table

def unpack(data, size):
    pos = 0; buf = 0; used = 32                      # bit reader: buf holds the last 32 bits read, "used" of the low 8+24 are consumed
    data = data + bytes(8)

    def bits(n):
        nonlocal pos, buf, used
        while used >= 8:
            buf = ((buf << 8) | data[pos]) & 0xFFFFFFFF; pos += 1; used -= 8
        v = ((buf >> (8 - used)) & 0xFFFFFF) >> (24 - n)
        used += n
        return v

    def symbol(tree):
        nonlocal pos, buf, used
        while used >= 8:
            buf = ((buf << 8) | data[pos]) & 0xFFFFFFFF; pos += 1; used -= 8
        v = (buf >> (8 - used)) & 0xFFFE00
        limit, base, symbols, table = tree
        if v < limit[8]: n = table[v >> 16]
        else:
            n = 9
            while n < 15 and v >= limit[n]: n += 1
        used += n
        return symbols[base[n] + ((v - limit[n - 1]) >> (24 - n))]

    previous = [0] * N_ALL

    def read_tables():
        """code lengths of the three trees, stored as differences to the previous block's and themselves Huffman coded"""
        if not bits(1): previous[:] = [0] * N_ALL
        pre = huffman([bits(4) for _ in range(N_PRE)])
        lengths = [0] * N_ALL; i = 0
        while i < N_ALL:
            s = symbol(pre)
            if s < 16: lengths[i] = (previous[i] + s) & 15; i += 1
            else:
                if s == 16: n, value = bits(2) + 3, lengths[i - 1]
                elif s == 17: n, value = bits(3) + 3, 0
                else: n, value = bits(7) + 11, 0
                for _ in range(min(n, N_ALL - i)): lengths[i] = value; i += 1
        previous[:] = lengths
        low = lengths[N_MAIN + N_LEN:]
        return huffman(lengths[:N_MAIN]), huffman(lengths[N_MAIN:N_MAIN + N_LEN]), huffman(low), any(n != 3 for n in low)

    main, length_tree, low_tree, use_low = read_tables()
    out = bytearray(); h0 = h1 = h2 = 0              # the last three distances
    while len(out) < size:
        s = symbol(main)
        if s < 256: out.append(s); continue
        if s >= 0x2D0:                                # new block
            main, length_tree, low_tree, use_low = read_tables(); continue
        slot, n = divmod(s - 256, 8)
        length = n + 2
        if n == 7:
            t = symbol(length_tree)
            length += LEN_BASE[t] + bits(LEN_BITS[t])
        extra = DIST_BITS[slot]
        if use_low and extra >= 3:
            high = bits(extra - 3)
            d = DIST_BASE[slot] + symbol(low_tree) + high * 8
        else:
            d = DIST_BASE[slot] + bits(extra)
        if d >= 3: h2, h1, h0 = h1, h0, d - 3
        elif d == 1: h0, h1 = h1, h0
        elif d == 2: h0, h2 = h2, h0
        start = len(out) - (h0 + 1)
        if start < 0: raise PatchError("damaged data (distance)")
        if h0 + 1 >= length: out += out[start:start + length]
        else:                                         # overlapping: the bytes repeat
            piece = out[start:]
            out += (piece * (length // len(piece) + 1))[:length]
    return out

# ---------------------------------------------------------------- 3. the call filter
def unfilter(code):
    """after CALL (E8) / JMP (E9) stands the target's offset from the start of the section: make it relative again"""
    end = len(code) - 5; i = 0
    find_e8 = code.find; e8 = find_e8(0xE8); e9 = find_e8(0xE9)
    while True:
        if 0 <= e8 < i: e8 = find_e8(0xE8, i)
        if 0 <= e9 < i: e9 = find_e8(0xE9, i)
        i = min(x for x in (e8, e9, end) if x >= 0)
        if i >= end: return
        struct.pack_into("<I", code, i + 1, (struct.unpack_from("<I", code, i + 1)[0] - i) & 0xFFFFFFFF)
        i += 5

# ---------------------------------------------------------------- 4. imports (the Windows functions the DLL uses: where their table starts, DLL, names)
IMPORTS = (
    (0xD2E000, "advapi32.dll",
        "RegOpenKeyA RegQueryValueExA RegCloseKey RegOpenKeyExA "),
    (0xD2E014, "comctl32.dll",
        "#17 "),
    (0xD2E01C, "dinput8.dll",
        "DirectInput8Create "),
    (0xD2E024, "dsound.dll",
        "#1 "),
    (0xD2E02C, "gdi32.dll",
        "ExtTextOutA SetTextAlign SetMapMode SetTextColor DeleteDC CreateDIBSection GetDeviceCaps GetTextExtentPoint32A CreateCompatibleDC "
        "SetBkColor SelectObject CreateFontA DeleteObject "),
    (0xD2E064, "imm32.dll",
        "ImmGetCompositionStringA ImmSetOpenStatus ImmNotifyIME ImmGetOpenStatus ImmGetCandidateListA ImmReleaseContext "
        "ImmSetConversionStatus ImmGetContext ImmSetCompositionStringA ImmGetConversionStatus "),
    (0xD2E090, "kernel32.dll",
        "InterlockedExchange GetCurrentProcess LCMapStringW Sleep lstrcpyA QueryPerformanceCounter lstrlenA GetPrivateProfileStringA "
        "lstrcatA GetPrivateProfileIntA WritePrivateProfileStringA GlobalLock GlobalUnlock GlobalFree WaitForSingleObject CloseHandle "
        "FindFirstFileA WriteFile CreateFileA GetFileSize ReadFile FindClose InitializeCriticalSection DeleteCriticalSection "
        "GetModuleHandleA MulDiv MultiByteToWideChar WideCharToMultiByte GetLocalTime GetVersionExA SetThreadPriority SetEvent "
        "SetThreadExecutionState SuspendThread CreateEventA ResumeThread CreateDirectoryA SetCurrentDirectoryA GetSystemDirectoryA "
        "GetCurrentDirectoryA ResetEvent EnterCriticalSection SetConsoleTextAttribute LeaveCriticalSection GetConsoleScreenBufferInfo "
        "GetOverlappedResult WaitForMultipleObjects VirtualFree GetStdHandle TerminateProcess VirtualAlloc CreateThread "
        "TryEnterCriticalSection lstrcpynA lstrcmpA SetFilePointer DeleteFileA OutputDebugStringA SetThreadAffinityMask GetCurrentThread "
        "GetCurrentThreadId LocalFree FormatMessageA IsProcessorFeaturePresent DebugBreak HeapFree GetProcessHeap GetProcAddress "
        "LoadLibraryA GetProfileIntA FatalAppExitA UnhandledExceptionFilter SetUnhandledExceptionFilter IsDebuggerPresent "
        "GetSystemTimeAsFileTime FileTimeToSystemTime FileTimeToLocalFileTime ExitThread HeapReAlloc ExitProcess InterlockedIncrement "
        "InterlockedDecrement GetCommandLineA RtlUnwind HeapDestroy HeapCreate GetModuleFileNameA TlsGetValue TlsAlloc TlsSetValue TlsFree "
        "GetUserDefaultLCID SetLastError HeapSize GetConsoleCP GetConsoleMode RaiseException SetHandleCount GetFileType GetStartupInfoA "
        "GetTimeZoneInformation GetCPInfo GetACP GetOEMCP IsValidCodePage LCMapStringA GetLocaleInfoA EnumSystemLocalesA IsValidLocale "
        "GetStringTypeA GetStringTypeW FlushFileBuffers FreeEnvironmentStringsA GetEnvironmentStrings FreeEnvironmentStringsW "
        "GetEnvironmentStringsW GetTickCount GetCurrentProcessId WriteConsoleA GetConsoleOutputCP WriteConsoleW SetStdHandle GetLocaleInfoW"
        " CompareStringA CompareStringW SetEnvironmentVariableA SetEndOfFile GetLastError HeapAlloc "),
    (0xD2E298, "netapi32.dll",
        "Netbios "),
    (0xD2E2A0, "shell32.dll",
        "ShellExecuteA "),
    (0xD2E2A8, "shlwapi.dll",
        "PathIsDirectoryA "),
    (0xD2E2B0, "user32.dll",
        "GetAsyncKeyState SetWindowLongA ShowWindow SetMenu SetForegroundWindow GetMonitorInfoA DeleteMenu SetWindowPos UnregisterClassA "
        "GetWindowThreadProcessId MoveWindow GetWindowLongA RemoveMenu AttachThreadInput TranslateMessage PostQuitMessage MonitorFromPoint "
        "GetMessageA RegisterClassExA ShowCursor CreateWindowExA DispatchMessageA LoadIconA GetSystemMenu TranslateAcceleratorA "
        "GetForegroundWindow MonitorFromWindow SystemParametersInfoA SetTimer PostMessageA OpenClipboard KillTimer GetKeyState "
        "GetCaretBlinkTime IsClipboardFormatAvailable GetClipboardData DefWindowProcA SetFocus SendMessageA CloseClipboard GetCursorPos "
        "LoadCursorA ClientToScreen keybd_event SetCursor ScreenToClient SetCursorPos ClipCursor PtInRect SetClassLongA wsprintfA "
        "GetClientRect IsIconic MessageBoxA GetWindowRect "),
    (0xD2E390, "winmm.dll",
        "timeGetTime timeBeginPeriod "),
    (0xD2E39C, "ws2_32.dll",
        "#9 #16 #21 #4 #19 #8 #22 #11 #6 #52 #10 #111 #1 #18 #151 #116 #115 #112 #23 #7 #3 "),
    (0xD2E3F4, "d3d8.dll",
        "Direct3DCreate8 "),
    (0xD2E3FC, "gdiplus.dll",
        "GdipCreateBitmapFromScan0 GdipBitmapSetPixel GdipCloneImage GdipSaveImageToFile GdipFree GdipAlloc GdipGetImageEncodersSize "
        "GdiplusStartup GdipDisposeImage GdiplusShutdown GdipGetImageEncoders "),
    (0xD2E42C, "iphlpapi.dll",
        "GetAdaptersInfo "),
    (0xD2E434, "ogg.dll",
        "ogg_stream_reset_serialno ogg_stream_packetpeek ogg_page_eos ogg_stream_init ogg_sync_buffer ogg_page_granulepos "
        "ogg_stream_packetout ogg_sync_wrote ogg_sync_init ogg_sync_reset ogg_page_continued ogg_sync_clear ogg_page_serialno "
        "ogg_stream_pagein ogg_sync_pageseek ogg_stream_reset ogg_stream_clear "),
    (0xD2E47C, "vorbis.dll",
        "vorbis_dsp_clear vorbis_synthesis_restart vorbis_block_clear vorbis_synthesis vorbis_info_clear vorbis_synthesis_init "
        "vorbis_comment_clear vorbis_synthesis_trackonly vorbis_synthesis_read vorbis_synthesis_blockin vorbis_synthesis_pcmout "
        "vorbis_info_blocksize vorbis_packet_blocksize vorbis_block_init vorbis_synthesis_headerin vorbis_info_init vorbis_comment_init "),
)

# ---------------------------------------------------------------- 5. the changes, and writing the DLL
CAVE_CODE = bytes.fromhex(      # text routine: prints "...%3d0" / "...%2d0" formats without the last 0 (same as the Forward.5 patch)
    "9c608d5c242ce825000000619d5589e583ec20e9c44527fb9c608d5c2430e80d000000619d5589e583ec20e92c6627fb8b3385f6744931c9803c0e00"
    "74074183f92972f4c383f9047235807c0eff30752e807c0efe647527807c0efc257520807c0efd337407807c0efd327512e8000000005f83c712893b"
    "49fcf3a4c60700c3")
CAVE_AT, CAVE_ROOM = 0x5A8CA60, 176
NEW = 0x5A8B000                 # the added section: new import tables and the text routine
OEP = 0xD073A2                  # the game's own entry point

# places that read the raw multiplier table -> multiply by / load 100 instead
SITES = {0x3B65F: "0faf0c90", 0x3FFD61: "0faf0c90", 0x460843: "0faf0c90", 0x460A01: "0faf0c82", 0x46CDAB: "0faf0c82", 0x47274E: "8b3488",
         0x472A6B: "8b3488", 0x50969D: "0faf0c82", 0x51EBA1: "0faf0c90", 0x51F264: "0faf0c82", 0x5C66F8: "0faf0c82", 0xB367BB: "8b0cba"}
NEWSITE = {"0faf0c90": "6bc96490", "0faf0c82": "6bc96490", "8b3488": "6a645e", "8b0cba": "6a6459"}

PACKED = ((0x1000, 0xD2D000), (0x1059000, 0xAF000), (0x592A000, 0x1000), (0x5972000, 0x119000))   # section address, unpacked size
PLAIN = (0xD2E000, 0x592B000)                                                                    # sections stored as they are

def build(original, progress=None):
    """original mhfo.dll bytes -> patched mhfo.dll bytes; raises PatchError, never returns anything but the tested result"""
    if hashlib.sha256(original).hexdigest() != STOCK_SHA: raise PatchError("this is not the G5.2 mhfo.dll the patch was made for")
    say = progress or (lambda text: None)
    peo = struct.unpack_from("<I", original, 0x3C)[0]; opt = struct.unpack_from("<H", original, peo + 20)[0]; O = peo + 24
    sections = {}
    for i in range(struct.unpack_from("<H", original, peo + 6)[0]):
        va, size, at = struct.unpack_from("<III", original, O + opt + 40 * i + 12)
        sections[va] = original[at:at + size]
    img = bytearray(NEW)
    for va in PLAIN: img[va:va + len(sections[va])] = sections[va]
    for n, (va, size) in enumerate(PACKED, 1):
        say("unpacking part %d of %d" % (n, len(PACKED)))
        raw = sections[va]
        plain = unpack(raw[:8] + rc4(hashlib.md5(raw[:8]).digest(), raw[8:]), size)         # the header is also the start of the stream
        if va == 0x1000: unfilter(plain)
        img[va:va + len(plain)] = plain
    say("patching")

    # import tables
    img[0xD2E000:0xD2E4C4] = bytes(0x4C4)
    blob = bytearray()
    def put(data, align=4):
        while len(blob) % align: blob.append(0)
        at = NEW + len(blob); blob.extend(data); return at
    desc = put(bytes(20 * (len(IMPORTS) + 1)))
    for k, (first, dll, names) in enumerate(IMPORTS):
        entries = []
        for name in names.split():
            entries.append(0x80000000 | int(name[1:]) if name[0] == "#" else put(b"\0\0" + name.encode() + b"\0", 2))
        table = struct.pack("<%dI" % (len(entries) + 1), *entries, 0)
        lookup = put(table); nm = put(dll.encode() + b"\0", 2)
        img[first:first + len(table)] = table
        blob[desc - NEW + 20 * k:desc - NEW + 20 * k + 20] = struct.pack("<5I", lookup, 0, 0, nm, first)

    # the text routine, and the two text functions (sprintf, vsnprintf) jumping into it
    while NEW + len(blob) < CAVE_AT: blob.append(0)
    blob.extend(CAVE_CODE + bytes(CAVE_ROOM - len(CAVE_CODE)))
    second = next(i for i in range(10, 60) if CAVE_CODE[i:i + 2] == b"\x9c\x60")
    changes = [(f, bytes.fromhex("558bec83ec20"), b"\xe9" + ((CAVE_AT + e - (f + 5)) & 0xFFFFFFFF).to_bytes(4, "little") + b"\x90")
               for f, e in ((0xD01036, 0), (0xD030B6, second))]
    changes += [(rva, b"0", b"\0") for rva in (0x1032D93, 0x1032D9B)]
    changes += [(rva, bytes.fromhex(old), bytes.fromhex(NEWSITE[old])) for rva, old in SITES.items()]
    for rva, old, new in changes:
        if img[rva:rva + len(old)] != old: raise PatchError("unexpected code at %X" % rva)
        img[rva:rva + len(old)] = new

    # write the DLL
    end = 0x5972000
    while True:
        size = struct.unpack_from("<I", img, end + 4)[0]
        if not size: break
        end += size
    secs = ((b".text", 0x1000, 0xD2D000), (b".rdata", 0xD2E000, 0x32B000), (b".data", 0x1059000, 0x48D1000), (b".data1", 0x592A000, 0x1000),
            (b".rsrc", 0x592B000, 0x47000), (b".reloc", 0x5972000, 0x119000), (b".truer", NEW, (len(blob) + 0xFFF) & ~0xFFF))
    img += blob
    hdr = bytearray(0x1000); hdr[:O + opt] = original[:O + opt]
    struct.pack_into("<H", hdr, peo + 6, len(secs))
    struct.pack_into("<I", hdr, O + 16, OEP)
    struct.pack_into("<II", hdr, O + 32, 0x1000, 0x200)
    struct.pack_into("<III", hdr, O + 56, NEW + secs[-1][2], 0x1000, 0)
    dirs = {0: (0x10587C0, 0x46), 1: (desc, 20 * (len(IMPORTS) + 1)), 2: (0x592B000, 0x46AB0), 5: (0x5972000, end - 0x5972000),
            6: (0xD2E6E0, 0x1C), 12: (0xD2E000, 0x4C4)}
    for i in range(16): struct.pack_into("<II", hdr, O + 96 + 8 * i, *dirs.get(i, (0, 0)))
    body = []; at = 0x1000
    for i, (name, va, vsize) in enumerate(secs):
        data = bytes(img[va:va + vsize]).rstrip(b"\0"); raw = (len(data) + 0x1FF) & ~0x1FF
        struct.pack_into("<8sIIII12xI", hdr, O + opt + 40 * i, name, vsize, va, raw, at if raw else 0, 0xE0000040 if i else 0xE0000020)
        body.append(data + bytes(raw - len(data))); at += raw
    result = bytes(hdr) + b"".join(body)
    if hashlib.sha256(result).hexdigest() != PATCHED_SHA: raise PatchError("the result differs from the tested file")
    return result
