import sys, os, json, subprocess, numpy as np, sherpa_onnx, soundfile as sf
sys.path.insert(0, os.path.dirname(__file__))
from alerts import LANGS, MSG_IDS
T, OUT = sys.argv[1], sys.argv[2]
V = {"ar": "vits-piper-ar_JO-kareem-medium/ar_JO-kareem-medium.onnx",
     "hi": "vits-piper-hi_IN-pratham-medium/hi_IN-pratham-medium.onnx",
     "ne": "vits-piper-ne_NP-google-medium/ne_NP-google-medium.onnx",
     "en": "vits-piper-en_US-ryan-high/en_US-ryan-high.onnx"}
engines = {}
def eng(k):
    if k not in engines:
        m = f"{T}/{V[k]}"; d = os.path.dirname(m)
        cfg = sherpa_onnx.OfflineTtsConfig(model=sherpa_onnx.OfflineTtsModelConfig(
            vits=sherpa_onnx.OfflineTtsVitsModelConfig(model=m, lexicon="", tokens=f"{d}/tokens.txt", data_dir=f"{d}/espeak-ng-data", length_scale=1.1), num_threads=4))
        engines[k] = sherpa_onnx.OfflineTts(cfg)
    return engines[k]
chime = None
def beep(sr):
    t = np.arange(int(sr*0.18))/sr
    tone = lambda f: 0.35*np.sin(2*np.pi*f*t)*np.hanning(len(t))
    return np.concatenate([tone(880), np.zeros(int(sr*0.05)), tone(1320), np.zeros(int(sr*0.25))]).astype(np.float32)
manifest = {}
for code, L in LANGS.items():
    manifest[code] = {"folder": L["folder"], "name": L["name"], "text": L["text"], "audio": bool(L["voice"])}
    if not L["voice"]: continue
    os.makedirs(f"{OUT}/{L['folder']}", exist_ok=True)
    spoken = L.get("speak", L["text"])
    for mid, txt in zip(MSG_IDS, spoken):
        a = eng(L["voice"]).generate(txt, sid=0, speed=1.0)
        s = np.array(a.samples, dtype=np.float32); sr = a.sample_rate
        s = s / (np.abs(s).max() + 1e-6) * 0.9
        full = np.concatenate([beep(sr), s, np.zeros(int(sr*0.3), dtype=np.float32)])
        wav = f"{OUT}/{L['folder']}/{mid}.wav"; sf.write(wav, full, sr, subtype="PCM_16")
        subprocess.run(["ffmpeg", "-loglevel", "error", "-y", "-i", wav, "-ar", "44100", "-ac", "1", "-b:a", "96k", wav[:-4]+".mp3"], check=True)
        os.remove(wav)
    print(code, "done")
json.dump(manifest, open(f"{OUT}/alerts.json", "w"), ensure_ascii=False, indent=1)
