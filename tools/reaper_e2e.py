#!/usr/bin/env python3
# End-to-end REAPER check (ticket 24): renders tiny projects through the installed ShiftKey.vst3 with REAPER's CLI and
# asserts the pitch of a 220 Hz sine follows the MIDI. Binding 60 = +12 (440 Hz, 2..4 s), 36 = -12 (110 Hz, 5..6 s).
# Run from WSL: python3 tools/reaper_e2e.py   (REAPER closed; output in build/reaper_e2e/). Exit 0 = pass.
import base64, html, json, math, os, struct, subprocess, sys, wave

REAPER = "/mnt/d/Program Files/REAPER (x64)/reaper.exe"
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "build", "reaper_e2e")
WIN = subprocess.run(["wslpath", "-w", OUT], capture_output=True, text=True).stdout.strip()

# REAPER VST3 chunk around JUCE's "VC2!" state (from a REAPER-saved project). The two size fields at 48/60 count the XML.
HEAD = bytes.fromhex("35d83f21ee5eedfe020000000100000000000000020000000000000002000000010000000000000002000000000000006c15000001000000ffff10005c15000001000000")
HEAD_XML = 5399
TAIL = bytes.fromhex("0000000000000000004a554345507269766174654461746100010142797061737300010103001d000000000000004a55434550726976617465446174610000000000000000000010000000")

def vst_chunk():
    layout = {"version": 1, "name": "e2e", "globalDuration": {"num": 1, "den": 4},
              "shapes": [{"id": "instant", "name": "Instant", "points": [[0, 1], [1, 1]], "tension": [0]}],
              "bindings": [{"note": 60, "block": {"shape": "instant", "amount": 12.0}},
                           {"note": 36, "block": {"shape": "instant", "amount": -12.0}}]}
    params = dict(basePitch=0, dryAlign=1, engine=0, fine=0, formant=0, midiChannel=0, mix=1, mixLaw=0, quality=0)
    xml = ('<?xml version="1.0" encoding="UTF-8"?> <PARAMS fallbackBpm="120.0" fallbackMeterNum="4" fallbackMeterDen="4" layout="%s">'
           % html.escape(json.dumps(layout), quote=True)
           + "".join('<PARAM id="%s" value="%s"/>' % (k, float(v)) for k, v in sorted(params.items())) + "</PARAMS>").encode()
    h = bytearray(HEAD)
    for off in (48, 60):
        struct.pack_into("<I", h, off, struct.unpack_from("<I", h, off)[0] + len(xml) - HEAD_XML)
    blob = bytes(h) + b"VC2!" + struct.pack("<I", len(xml)) + xml + TAIL
    lines = [base64.b64encode(blob[:60]).decode()] + [base64.b64encode(blob[i:i + 96]).decode() for i in range(60, len(blob), 96)]
    return ('<FXCHAIN\nSHOW 0\nLASTSEL 0\nDOCKED 0\nBYPASS 0 0 0\n'
            '<VST "VST3: ShiftKey (llm-vst)" ShiftKey.vst3 0 "" 557832245{ABCDEF019182FAEB4C6C6D7653686B79} ""\n'
            + "\n".join(lines) + "\n>\nFXID {11111111-2222-3333-4444-555555555555}\nWAK 0 0\n>\n")

# 960 ppq at 120 bpm = 1920 ticks/s: 60 on 2..4 s, 36 on 5..6 s, CC123 at 8 s.
MIDI = ("<ITEM\nPOSITION 0\nLENGTH 8\n<SOURCE MIDI\nHASDATA 1 960 QN\n"
        "E 3840 90 3c 64\nE 3840 80 3c 00\nE 1920 90 24 64\nE 1920 80 24 00\nE 3840 b0 7b 00\n>\n>\n")

def project(name, tracks):
    p = ('<REAPER_PROJECT 0.1 "7.0" 0\nSAMPLERATE 48000 0 0\nTEMPO 120 4 4\nRENDER_FILE "%s\\%s.wav"\nRENDER_FMT 0 1 48000\n'
         "RENDER_1X 0\nRENDER_RANGE 1 0 0 18 1000\nRENDER_STEMS 0\n<RENDER_CFG\nZXZhdxgAAQ==\n>\n" % (WIN, name)) + tracks + ">\n"
    open(os.path.join(OUT, name + ".rpp"), "w", newline="\r\n").write(p)
    subprocess.run([REAPER, "-newinst", "-nosplash", "-renderproject", "%s\\%s.rpp" % (WIN, name)], timeout=180, check=True)

def freqs(path):   # Hz per 0.5 s window, zero crossings of channel 1
    w = wave.open(path); sw, ch, sr = w.getsampwidth(), w.getnchannels(), w.getframerate()
    b = w.readframes(w.getnframes())
    x = [int.from_bytes(b[i:i + sw], "little", signed=True) for i in range(0, len(b), sw * ch)]
    return [2 * sum(1 for a, c in zip(s, s[1:]) if a < 0 <= c) for s in (x[k:k + sr // 2] for k in range(0, len(x) - sr // 2 + 1, sr // 2))]

def main():
    os.makedirs(OUT, exist_ok=True)
    with wave.open(os.path.join(OUT, "sine220.wav"), "wb") as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(48000)
        w.writeframes(b"".join(struct.pack("<h", int(12000 * math.sin(2 * math.pi * 220 * i / 48000))) for i in range(48000 * 8)))
    audio = '<ITEM\nPOSITION 0\nLENGTH 8\n<SOURCE WAVE\nFILE "%s\\sine220.wav"\n>\n>\n' % WIN
    fx, recv = vst_chunk(), "AUXRECV 1 0 1 0 0 0 0 -1 0 -1:U 0 -1 ''\n"   # send from track 2: no audio, MIDI all channels
    project("same_track", "<TRACK\nNAME guitar\n" + fx + audio + MIDI + ">\n")
    for name, mute in (("send", 0), ("send_muted_src", 1)):
        project(name, "<TRACK\nNAME guitar\n" + recv + fx + audio + ">\n<TRACK\nNAME midi\nMUTESOLO %d 0 0\nMAINSEND 0 0\n" % mute + MIDI + ">\n")

    near = lambda f, hz: abs(f - hz) <= hz * 0.05
    shifted = lambda f: all(near(v, 220) for v in f[0:3]) and all(near(v, 440) for v in f[4:8]) \
        and near(f[9], 220) and all(near(v, 110) for v in f[10:12]) and all(near(v, 220) for v in f[12:16])
    fails = 0
    for name, want in (("same_track", True), ("send", True), ("send_muted_src", False)):
        f = freqs(os.path.join(OUT, name + ".wav"))
        ok = shifted(f) if want else all(near(v, 220) for v in f[:16])   # muted source track: REAPER mutes its sends
        print("%-15s %s  %s" % (name, "ok  " if ok else "FAIL", " ".join(map(str, f))))
        fails += not ok
    print("reaper_e2e: all passed" if not fails else "reaper_e2e: %d FAILED" % fails)
    return 1 if fails else 0

if __name__ == "__main__":
    sys.exit(main())
