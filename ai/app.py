"""SABQ Risk API - سبق
Run: python -m uvicorn app:app --host 0.0.0.0 --port 8000
Docs: http://localhost:8000/docs
"""

import json
import time
from pathlib import Path
from datetime import datetime
from typing import List, Literal

from fastapi import FastAPI, HTTPException
from pydantic import BaseModel, Field
from fastapi.middleware.cors import CORSMiddleware

import predictor


app = FastAPI(title="SABQ Risk API - سبق")

app.add_middleware(
    CORSMiddleware,
    allow_origins=["*"],
    allow_methods=["*"],
    allow_headers=["*"]
)


# 1. Work types
WorkType = Literal[
    "ground",
    "height",
    "excavation",
    "electrical",
    "heavy_machinery",
    "concrete"
]


# 2. Full input for prediction
class ZoneInput(BaseModel):
    zone_id: str = Field(..., examples=["Z-2-3"])
    hour: int = Field(..., ge=0, le=23)
    temperature: float
    humidity: float = Field(..., ge=0, le=100)
    vibration: float = Field(..., ge=0, le=10)
    wind_speed: float = Field(..., ge=0)
    work_type: WorkType
    workers_count: int = Field(..., ge=0)
    shift_hours: float = Field(..., ge=0)
    recent_incidents: int = Field(0, ge=0)


# 3. Existing API endpoints
@app.get("/health")
def health():
    return {"status": "ok"}


@app.post("/predict")
def predict(z: ZoneInput):
    return predictor.predict(z.model_dump())


@app.post("/heatmap")
def heatmap(zones: List[ZoneInput]):
    return predictor.heatmap(
        [z.model_dump() for z in zones]
    )


# 4. Store engineer-entered zone information
# Demo defaults so the station works right after start (engineer can overwrite with POST /zone)
zone_data = {
    "Z-A": {"zone_id": "Z-A", "work_type": "ground",          "workers_count": 12, "shift_hours": 8,  "recent_incidents": 0},
    "Z-B": {"zone_id": "Z-B", "work_type": "height",          "workers_count": 6,  "shift_hours": 10, "recent_incidents": 1},
    "Z-C": {"zone_id": "Z-C", "work_type": "heavy_machinery", "workers_count": 4,  "shift_hours": 9,  "recent_incidents": 0},
}


class ZoneSetup(BaseModel):
    zone_id: str
    work_type: WorkType
    workers_count: int = Field(..., ge=0)
    shift_hours: float = Field(..., ge=0)
    recent_incidents: int = Field(0, ge=0)


# 5. Engineer configures a zone
@app.post("/zone")
def save_zone(z: ZoneSetup):
    zone_data[z.zone_id] = z.model_dump()

    return {
        "message": "Zone saved successfully",
        "zone_id": z.zone_id
    }


# 6. Station sensor readings
class StationReading(BaseModel):
    zone_id: str
    hour: int = Field(..., ge=0, le=23)
    temperature: float
    humidity: float = Field(..., ge=0, le=100)
    vibration: float = Field(..., ge=0, le=10)
    wind_speed: float = Field(..., ge=0)
    forecast: bool = False      # True = Open-Meteo forecast hour (not stored as live status)
    light: float | None = None  # site lighting 0-100 % from the station LDR (optional)
    noise: int | None = None    # sound sensor peak-to-peak (0-4095)
    loud: bool | None = None    # station decided "noisy"
    near: bool | None = None    # IR proximity sensor: someone at the zone edge
    motion: bool | None = None  # PIR motion
    demo: bool | None = None    # station in demo mode
    local_level: int | None = None  # level the station shows (after its own noise/proximity rules)


def pick_alert(d, risk_level):
    """Voice message id for the helmet tag (same logic as app/index.html pickMessage)."""
    if risk_level == "low":
        return "001"
    windy = d["wind_speed"] > 30 and d["work_type"] in ("height", "heavy_machinery")
    if risk_level == "medium":
        return "002" if d["temperature"] >= 38 else "006"
    if windy and d["wind_speed"] >= 40:
        return "004"
    if d["temperature"] >= 40:
        return "003"
    return "004" if windy else "006"


live_status = {}   # zone_id -> last live result (read by helmet tags)
events = []        # fall alerts etc. (read by the dashboard)


# 7. Combine readings and predict risk
@app.post("/reading")
def receive_reading(r: StationReading):

    # Check whether engineer configured this zone
    if r.zone_id not in zone_data:
        raise HTTPException(
            status_code=404,
            detail="Zone not configured by engineer"
        )

    # Combine station readings with engineer data
    combined = {
        **zone_data[r.zone_id],
        **r.model_dump()
    }

    # Predict risk using existing AI model
    result = predictor.predict(combined)

    # Convert risk category to alarm level
    level_map = {
        "low": 0,
        "medium": 1,
        "high": 2
    }

    risk_level = result["risk_level"]
    # Expert rule on top of the model: poor lighting raises a LOW zone to MEDIUM
    low_light = r.light is not None and r.light < 20
    if low_light and risk_level == "low":
        risk_level = "medium"
    level = level_map[risk_level]

    out = {
        "zone_id": r.zone_id,
        "level": level,
        "risk_level": risk_level,
        "risk_score": result["risk_score"],
        "alert_id": pick_alert(combined, risk_level),
        "low_light": low_light,
    }
    if not r.forecast:
        # the website/helmets show what the station shows (model level raised by the station's
        # heat/noise/proximity rules); the station itself keeps receiving the pure model level
        shown = dict(out)
        if r.local_level is not None and r.local_level > level:
            shown["level"] = r.local_level
            shown["risk_level"] = ["low", "medium", "high"][r.local_level]
            shown["alert_id"] = pick_alert(combined, shown["risk_level"])
        live_status[r.zone_id] = {**shown, "temperature": r.temperature, "humidity": r.humidity,
                                  "wind_speed": r.wind_speed, "time": datetime.now().strftime("%H:%M:%S"),
                                  "noise": r.noise, "loud": r.loud, "near": r.near, "motion": r.motion,
                                  "demo": r.demo, "command": commands.get(r.zone_id, {}).get("seq", 0),
                                  "ts": time.time()}

    # Return alarm level to station
    return out


# 8. Helmet tags poll the live level of their zone
def zone_view(zone_id: str):
    """What the website and the helmets show for a zone: a level forced on the control panel wins,
    otherwise the last station reading. None = no reading and no manual level."""
    live = live_status.get(zone_id)
    lvl = commands.get(zone_id, {}).get("level")
    if lvl is not None:
        base = live or {}
        return {**base, "zone_id": zone_id, "level": lvl, "risk_level": ["low", "medium", "high"][lvl],
                "alert_id": {0: "001", 1: "002", 2: "003"}[lvl],
                # keep the station score only if it agrees with the forced level, so "HIGH 30" never shows
                "risk_score": base["risk_score"] if base.get("level") == lvl and "risk_score" in base else [15, 50, 85][lvl],
                "source": "website",
                "time": datetime.now().strftime("%H:%M:%S")}
    return dict(live) if live else None


@app.get("/status/{zone_id}")
def zone_status(zone_id: str, worker_id: str | None = None):
    out = zone_view(zone_id)
    if out is None:
        if zone_id not in zone_data:
            raise HTTPException(status_code=404, detail="Unknown zone")
        # no station yet: helmets start safe until the station or the website sets a level
        out = {"zone_id": zone_id, "level": 0, "risk_level": "low", "alert_id": "001", "source": "default"}
    if worker_id and worker_id not in workers:      # a new helmet shows up by itself (no manual add needed)
        workers[worker_id] = {"worker_id": worker_id, "name": "", "zone_id": zone_id, "lang": 1}
        save_workers()
    w = workers.get(worker_id) if worker_id else None
    if w:
        out["lang"] = w["lang"]          # SD folder chosen on the website (1 ar, 2 ur, 3 hi, 4 bn, 5 ne, 6 en)
        out["assigned_zone"] = w["zone_id"]
    out = dict(out)
    if demo_fall.pop(zone_id, False):
        out["demo_fall"] = True          # one-shot: helmet runs its full fall sequence (website "demo fall" button)
    return out


demo_fall = {}   # zone_id -> True until a helmet in that zone picks it up


@app.post("/demo-fall/{zone_id}")
def trigger_demo_fall(zone_id: str):
    demo_fall[zone_id] = True
    return {"zone_id": zone_id, "queued": True}


# 8b. All zones at once (site website / CAD plan)
@app.get("/status-all")
def status_all():
    return {"zones": {z: {**zone_data.get(z, {}), **(zone_view(z) or {})} for z in set(zone_data) | set(live_status)},
            "workers": list(workers.values()),
            "vitals": {w: vitals_summary(w) for w in vitals}}


# 8c. Workers: language + zone set from the website, read by the helmet tag
class Worker(BaseModel):
    worker_id: str
    name: str = ""
    zone_id: str = "Z-B"
    lang: int = Field(1, ge=1, le=6)


WORKERS_FILE = Path(__file__).with_name("workers.json")   # kept across server restarts


def save_workers():
    try:
        WORKERS_FILE.write_text(json.dumps(workers, ensure_ascii=False, indent=1), encoding="utf-8")
    except OSError:
        pass


try:
    workers = json.loads(WORKERS_FILE.read_text(encoding="utf-8"))
except (OSError, ValueError):
    workers = {}


@app.post("/worker")
def save_worker(w: Worker):
    workers[w.worker_id] = w.model_dump()
    save_workers()
    return workers[w.worker_id]


@app.get("/workers")
def list_workers():
    return list(workers.values())


# 9. Helmet tag reports a fall
class FallEvent(BaseModel):
    worker_id: str
    zone_id: str
    type: str = "fall"


fall_alerts = {}   # zone -> active fall/SOS alert, shown on that zone's station for 20 s


@app.post("/fall")
def report_fall(e: FallEvent):
    ev = {**e.model_dump(), "time": datetime.now().strftime("%H:%M:%S")}
    events.append(ev)
    if e.type in ("fall", "sos"):
        fall_alerts[e.zone_id] = {"type": e.type, "worker_id": e.worker_id, "id": len(events),
                                  "until": datetime.now().timestamp() + 20}
    elif e.type in ("ack", "fall_cancelled"):
        fall_alerts.pop(e.zone_id, None)
    return {"message": "received", **ev}


# 10. Other events: zone_entry (station PIR), ack / fall_cancelled (helmet touch button)
@app.post("/event")
def report_event(e: FallEvent):
    return report_fall(e)


# 11. Remote control from the website -> station polls GET /command/{zone}
class Command(BaseModel):
    zone_id: str
    demo: bool | None = None            # demo mode on/off
    offset: float | None = None         # demo temperature offset (deg C)
    relay: Literal["auto", "on", "off"] | None = None   # warning light
    message: str | None = None          # short text shown on the station LCD (<= 16 chars)
    level: int | None = Field(None, ge=-1, le=2)  # helmet level forced from the website (-1 = back to automatic)


commands = {}


@app.post("/command")
def set_command(c: Command):
    cur = commands.get(c.zone_id, {"zone_id": c.zone_id, "demo": False, "offset": 0.0,
                                   "relay": "auto", "message": "", "seq": 0})
    for k, v in c.model_dump().items():
        if v is not None and k != "zone_id":
            cur[k] = v
    if cur.get("level") == -1:
        cur["level"] = None             # automatic again (station / model decides)
    cur["seq"] += 1
    commands[c.zone_id] = cur
    return cur


@app.get("/command/{zone_id}")
def get_command(zone_id: str):
    cmd = dict(commands.get(zone_id, {"zone_id": zone_id, "demo": False, "offset": 0.0,
                                      "relay": "auto", "message": "", "seq": 0}))
    a = fall_alerts.get(zone_id)
    cmd["alert"] = ({k: a[k] for k in ("type", "worker_id", "id")}
                    if a and a["until"] > datetime.now().timestamp() else None)
    return cmd


@app.get("/events")
def list_events(limit: int = 20):
    return events[-limit:][::-1]


# 12. Worker vitals: one profile per worker.
# Today the website can simulate readings; a helmet sensor (e.g. MAX30102 + skin temp)
# posts to the SAME endpoint later, so no other change is needed to add real sensors.
class Vitals(BaseModel):
    worker_id: str
    hr: float | None = Field(None, ge=20, le=250)          # heart rate (bpm)
    spo2: float | None = Field(None, ge=50, le=100)        # blood oxygen (%)
    body_temp: float | None = Field(None, ge=30, le=45)    # skin temperature (deg C)
    sweat: float | None = Field(None, ge=0, le=100)        # sweat / dehydration index (0-100)
    o2_air: float | None = Field(None, ge=0, le=25)        # ambient oxygen (%) for confined spaces
    source: Literal["sensor", "sim"] = "sensor"


vitals = {}            # worker_id -> {"history": [...], "baseline": {...} | None, "flags": [...], "swap": bool}
BASELINE_N = 10        # readings used to learn each worker's normal values
HISTORY_N = 60


def _flags(v: dict, zone_level: int | None) -> list:
    f = []
    if v.get("hr") is not None and v["hr"] >= 120: f.append("نبض مرتفع")
    if v.get("spo2") is not None and v["spo2"] < 92: f.append("أكسجين الدم منخفض")
    if v.get("body_temp") is not None and v["body_temp"] >= 38: f.append("حرارة الجسم مرتفعة")
    if v.get("sweat") is not None and v["sweat"] >= 80: f.append("تعرّق شديد / جفاف")
    if v.get("o2_air") is not None and v["o2_air"] < 19.5: f.append("أكسجين الهواء منخفض")
    if zone_level == 2 and v.get("hr") is not None and v["hr"] >= 100: f.append("إجهاد حراري محتمل")
    return f


def _avg(rows, key):
    xs = [r[key] for r in rows if r.get(key) is not None]
    return round(sum(xs) / len(xs), 1) if xs else None


def vitals_summary(worker_id: str) -> dict:
    p = vitals.get(worker_id)
    if not p:
        return {}
    return {"latest": p["history"][-1] if p["history"] else None, "baseline": p["baseline"],
            "flags": p["flags"], "swap": p["swap"], "source": p["history"][-1]["source"] if p["history"] else None}


@app.post("/vitals")
def post_vitals(v: Vitals):
    p = vitals.setdefault(v.worker_id, {"history": [], "baseline": None, "flags": [], "swap": False})
    row = {**v.model_dump(), "time": datetime.now().strftime("%H:%M:%S")}
    p["history"] = (p["history"] + [row])[-HISTORY_N:]
    w = workers.get(v.worker_id)
    zone = w["zone_id"] if w else None
    zl = (zone_view(zone) or {}).get("level") if zone else None

    # learn this worker's normal values from the first readings
    if p["baseline"] is None and len(p["history"]) >= BASELINE_N:
        first = p["history"][:BASELINE_N]
        p["baseline"] = {"hr": _avg(first, "hr"), "body_temp": _avg(first, "body_temp"), "spo2": _avg(first, "spo2")}

    old_flags, old_swap = set(p["flags"]), p["swap"]
    p["flags"] = _flags(row, zl)
    # helmet worn by someone else: resting readings no longer match the owner's profile
    b = p["baseline"]
    if b and b.get("hr") and zl != 2:
        recent = p["history"][-3:]
        hr3 = _avg(recent, "hr")
        t3 = _avg(recent, "body_temp")
        p["swap"] = bool(hr3 and abs(hr3 - b["hr"]) > 25 and (t3 is None or b.get("body_temp") is None or abs(t3 - b["body_temp"]) > 0.6))
    if p["flags"] and set(p["flags"]) != old_flags:
        events.append({"type": "vitals_alert", "worker_id": v.worker_id, "zone_id": zone or "-",
                       "detail": "، ".join(p["flags"]), "time": row["time"]})
    if p["swap"] and not old_swap:
        events.append({"type": "helmet_swap", "worker_id": v.worker_id, "zone_id": zone or "-", "time": row["time"]})
    return vitals_summary(v.worker_id)


@app.get("/vitals/{worker_id}")
def get_vitals(worker_id: str):
    p = vitals.get(worker_id)
    if not p:
        return {"worker_id": worker_id, "history": [], "baseline": None, "flags": [], "swap": False}
    return {"worker_id": worker_id, **p}


@app.post("/vitals/{worker_id}/reset")
def reset_vitals(worker_id: str):
    vitals.pop(worker_id, None)
    return {"worker_id": worker_id, "reset": True}


# 10. Engineers' daily log: who works where (zone + floor), their tasks today and a log of what happened
class Task(BaseModel):
    text: str
    done: bool = False
    due: str = ""                 # e.g. "14:00"


class Engineer(BaseModel):
    eng_id: str
    name: str
    discipline: str = "مدني"      # civil, safety, electrical, mechanical, equipment ...
    zone_id: str = "Z-A"
    floor: str = "الأرضي"
    activity: str = ""            # current activity shown on the card
    on_site: bool = True
    phone: str = ""
    tasks: List[Task] = []


class LogEntry(BaseModel):
    text: str
    kind: Literal["note", "progress", "issue", "inspection"] = "note"


engineers = {}
eng_logs = {}     # eng_id -> [{time, text, kind}]


def _seed_engineers():
    seed = [
        Engineer(eng_id="E-01", name="م. خالد العنزي", discipline="مدني · إنشائي", zone_id="Z-A", floor="الدور الثاني",
                 activity="صب بلاطة سقف الدور الثاني", phone="0500000001",
                 tasks=[Task(text="فحص حديد تسليح البلاطة", done=True, due="07:30"), Task(text="اعتماد القوالب والدعامات", done=True, due="09:00"),
                        Task(text="صب الخرسانة C35 (42 م³)", due="14:00"), Task(text="أخذ 6 مكعبات خرسانة للفحص", due="14:30")]),
        Engineer(eng_id="E-02", name="م. نورة الشمري", discipline="سلامة · HSE", zone_id="Z-B", floor="الدور الثالث",
                 activity="فحص السقالات والحماية من السقوط", phone="0500000002",
                 tasks=[Task(text="اجتماع السلامة الصباحي (Toolbox Talk)", done=True, due="06:45"), Task(text="فحص بطاقات السقالات Scafftag", done=True, due="08:00"),
                        Task(text="التحقق من أحزمة الأمان في الدور الثالث", due="11:00"), Task(text="تصريح عمل على ارتفاع للواجهة", due="13:00")]),
        Engineer(eng_id="E-03", name="م. فهد الرويلي", discipline="معدات · رافعات", zone_id="Z-C", floor="الأرضي",
                 activity="رفع حديد التسليح للدور الثالث بالرافعة البرجية", phone="0500000003",
                 tasks=[Task(text="الفحص اليومي للرافعة البرجية", done=True, due="06:30"), Task(text="رفع 8 طن حديد للدور الثالث", due="10:00"),
                        Task(text="إيقاف الرفع إذا الرياح > 40 كم/س", due="طوال اليوم")]),
        Engineer(eng_id="E-04", name="م. سارة القحطاني", discipline="كهرباء", zone_id="Z-A", floor="الدور الأول",
                 activity="تمديد مواسير الكهرباء قبل اللياسة", phone="0500000004",
                 tasks=[Task(text="فحص اللوحة الكهربائية المؤقتة", done=True, due="08:00"), Task(text="تمديد مواسير الإنارة - الجناح الشرقي", due="12:00"),
                        Task(text="استلام مواسير من المورد", due="15:00")]),
    ]
    logs = {
        "E-01": [("07:35", "تم فحص حديد البلاطة ومطابق للمخططات S-201", "inspection"), ("09:10", "اعتماد القوالب، جاهزين للصب بعد الظهر", "progress"),
                 ("11:20", "طلب تأجيل الصب إذا الحرارة فوق 40° حسب تنبيه سَبْق", "issue")],
        "E-02": [("06:50", "اجتماع السلامة: 24 عامل حضروا، الموضوع: العمل على ارتفاع", "note"), ("08:15", "سقالة رقم 3 بطاقتها حمراء، أُوقف العمل عليها", "issue")],
        "E-03": [("06:40", "فحص الرافعة سليم، حمل الاختبار OK", "inspection")],
        "E-04": [("08:10", "اللوحة المؤقتة سليمة، تم تركيب قاطع تسريب أرضي", "inspection")],
    }
    for e in seed:
        engineers[e.eng_id] = e.model_dump()
        eng_logs[e.eng_id] = [{"time": t, "text": x, "kind": k} for t, x, k in logs.get(e.eng_id, [])]


_seed_engineers()


@app.get("/engineers")
def list_engineers():
    return [{**e, "log": eng_logs.get(i, [])} for i, e in engineers.items()]


@app.post("/engineer")
def save_engineer(e: Engineer):
    old = engineers.get(e.eng_id)
    d = e.model_dump()
    if old and not d["tasks"]:
        d["tasks"] = old["tasks"]          # keep tasks when only the card details are updated
    engineers[e.eng_id] = d
    eng_logs.setdefault(e.eng_id, [])
    return d


@app.post("/engineer/{eng_id}/log")
def add_log(eng_id: str, entry: LogEntry):
    if eng_id not in engineers:
        raise HTTPException(status_code=404, detail="Unknown engineer")
    row = {**entry.model_dump(), "time": datetime.now().strftime("%H:%M")}
    eng_logs[eng_id].append(row)
    return row


@app.post("/engineer/{eng_id}/task")
def add_task(eng_id: str, t: Task):
    if eng_id not in engineers:
        raise HTTPException(status_code=404, detail="Unknown engineer")
    engineers[eng_id]["tasks"].append(t.model_dump())
    return engineers[eng_id]


@app.post("/engineer/{eng_id}/task/{idx}/toggle")
def toggle_task(eng_id: str, idx: int):
    e = engineers.get(eng_id)
    if not e or not (0 <= idx < len(e["tasks"])):
        raise HTTPException(status_code=404, detail="Unknown task")
    e["tasks"][idx]["done"] = not e["tasks"][idx]["done"]
    if e["tasks"][idx]["done"]:
        eng_logs[eng_id].append({"time": datetime.now().strftime("%H:%M"), "text": "أنجز: " + e["tasks"][idx]["text"], "kind": "progress"})
    return e
