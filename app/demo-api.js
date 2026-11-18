// SABQ online demo: a tiny in-browser copy of the SABQ API so site.html works without the laptop server.
// Loaded only by demo.html. Data is simulated (station readings, helmets, events) and resets on reload.
(function () {
  const now = () => new Date().toTimeString().slice(0, 8);
  const hm = () => new Date().toTimeString().slice(0, 5);
  const S = {
    zones: {
      "Z-A": { zone_id: "Z-A", work_type: "ground", workers_count: 12, shift_hours: 8, recent_incidents: 0, base: 43.5, hum: 32, wind: 18 },
      "Z-B": { zone_id: "Z-B", work_type: "height", workers_count: 6, shift_hours: 10, recent_incidents: 1, base: 35.5, hum: 30, wind: 12 },
      "Z-C": { zone_id: "Z-C", work_type: "heavy_machinery", workers_count: 4, shift_hours: 9, recent_incidents: 0, base: 27, hum: 28, wind: 8 },
    },
    commands: {},
    workers: {
      "W-07": { worker_id: "W-07", name: "عمر", zone_id: "Z-A", lang: 1 },
      "W-21": { worker_id: "W-21", name: "Bikash", zone_id: "Z-A", lang: 5 },
      "W-12": { worker_id: "W-12", name: "Ravi Kumar", zone_id: "Z-B", lang: 3 },
      "W-03": { worker_id: "W-03", name: "Imran", zone_id: "Z-B", lang: 2 },
      "W-15": { worker_id: "W-15", name: "Rahim", zone_id: "Z-C", lang: 4 },
    },
    events: [],
    vitals: {},
    engineers: [],
    logs: {},
    t0: Date.now(),
  };
  const T = (txt, done, due) => ({ text: txt, done: !!done, due: due || "" });
  S.engineers = [
    { eng_id: "E-01", name: "م. خالد العنزي", discipline: "مدني · إنشائي", zone_id: "Z-A", floor: "الدور الثاني", activity: "صب بلاطة سقف الدور الثاني", on_site: true, phone: "",
      tasks: [T("فحص حديد تسليح البلاطة", 1, "07:30"), T("اعتماد القوالب والدعامات", 1, "09:00"), T("صب الخرسانة C35 (42 م³)", 0, "14:00"), T("أخذ 6 مكعبات خرسانة للفحص", 0, "14:30")] },
    { eng_id: "E-02", name: "م. نورة الشمري", discipline: "سلامة · HSE", zone_id: "Z-B", floor: "الدور الثالث", activity: "فحص السقالات والحماية من السقوط", on_site: true, phone: "",
      tasks: [T("اجتماع السلامة الصباحي (Toolbox Talk)", 1, "06:45"), T("فحص بطاقات السقالات Scafftag", 1, "08:00"), T("التحقق من أحزمة الأمان في الدور الثالث", 0, "11:00"), T("تصريح عمل على ارتفاع للواجهة", 0, "13:00")] },
    { eng_id: "E-03", name: "م. فهد الرويلي", discipline: "معدات · رافعات", zone_id: "Z-C", floor: "الأرضي", activity: "رفع حديد التسليح للدور الثالث بالرافعة البرجية", on_site: true, phone: "",
      tasks: [T("الفحص اليومي للرافعة البرجية", 1, "06:30"), T("رفع 8 طن حديد للدور الثالث", 0, "10:00"), T("إيقاف الرفع إذا الرياح > 40 كم/س", 0, "طوال اليوم")] },
    { eng_id: "E-04", name: "م. سارة القحطاني", discipline: "كهرباء", zone_id: "Z-A", floor: "الدور الأول", activity: "تمديد مواسير الكهرباء قبل اللياسة", on_site: true, phone: "",
      tasks: [T("فحص اللوحة الكهربائية المؤقتة", 1, "08:00"), T("تمديد مواسير الإنارة - الجناح الشرقي", 0, "12:00"), T("استلام مواسير من المورد", 0, "15:00")] },
  ];
  S.logs = {
    "E-01": [["07:35", "تم فحص حديد البلاطة ومطابق للمخططات S-201", "inspection"], ["09:10", "اعتماد القوالب، جاهزين للصب بعد الظهر", "progress"], ["11:20", "طلب تأجيل الصب إذا الحرارة فوق 40° حسب تنبيه سَبْق", "issue"]],
    "E-02": [["06:50", "اجتماع السلامة: 24 عامل حضروا، الموضوع: العمل على ارتفاع", "note"], ["08:15", "سقالة رقم 3 بطاقتها حمراء، أُوقف العمل عليها", "issue"]],
    "E-03": [["06:40", "فحص الرافعة سليم، حمل الاختبار OK", "inspection"]],
    "E-04": [["08:10", "اللوحة المؤقتة سليمة، تم تركيب قاطع تسريب أرضي", "inspection"]],
  };
  for (const k in S.logs) S.logs[k] = S.logs[k].map(([time, text, kind]) => ({ time, text, kind }));

  const ev = (type, worker_id, zone_id, detail) => S.events.push({ type, worker_id, zone_id, time: now(), ...(detail ? { detail } : {}) });
  function heat(t, h) { return t + 0.05 * h; }
  function zoneView(z) {
    const d = S.zones[z], k = (Date.now() - S.t0) / 1000;
    const t = d.base + Math.sin(k / 23 + z.charCodeAt(2)) * 1.1;
    const hi = heat(t, d.hum);
    let lvl = hi >= 40 ? 2 : hi >= 32 ? 1 : 0;
    let score = Math.round(lvl === 2 ? 80 + (hi - 40) * 1.5 : lvl === 1 ? 40 + (hi - 32) * 3 : 10 + Math.max(0, hi - 20));
    const c = S.commands[z]; let source = "station";
    if (c && c.level != null) { if (c.level !== lvl) score = [15, 50, 85][c.level]; lvl = c.level; source = "website"; }
    return { ...d, temperature: +t.toFixed(1), humidity: d.hum, wind_speed: d.wind, level: lvl, risk_level: ["low", "medium", "high"][lvl],
      risk_score: Math.min(99, score), alert_id: ["001", "002", "003"][lvl], source, time: now(), loud: z === "Z-A" && Math.sin(k / 9) > 0.6, motion: z === "Z-C" };
  }
  function vsum(id) { const p = S.vitals[id]; if (!p) return {}; const L = p.history[p.history.length - 1] || null; return { latest: L, baseline: p.baseline, flags: p.flags, swap: p.swap, source: L ? L.source : null }; }
  const avg = (rows, k) => { const x = rows.map(r => r[k]).filter(v => v != null); return x.length ? +(x.reduce((a, b) => a + b, 0) / x.length).toFixed(1) : null; };
  function postVitals(v) {
    const p = S.vitals[v.worker_id] = S.vitals[v.worker_id] || { history: [], baseline: null, flags: [], swap: false };
    const row = { ...v, time: now() }; p.history = p.history.concat([row]).slice(-60);
    const w = S.workers[v.worker_id], zl = w ? zoneView(w.zone_id).level : null;
    if (!p.baseline && p.history.length >= 10) { const f = p.history.slice(0, 10); p.baseline = { hr: avg(f, "hr"), body_temp: avg(f, "body_temp"), spo2: avg(f, "spo2") }; }
    const fl = [];
    if (row.hr >= 120) fl.push("نبض مرتفع"); if (row.spo2 != null && row.spo2 < 92) fl.push("أكسجين الدم منخفض");
    if (row.body_temp >= 38) fl.push("حرارة الجسم مرتفعة"); if (row.sweat >= 80) fl.push("تعرّق شديد / جفاف");
    if (row.o2_air != null && row.o2_air < 19.5) fl.push("أكسجين الهواء منخفض"); if (zl === 2 && row.hr >= 100) fl.push("إجهاد حراري محتمل");
    const old = p.flags.join(), oldSwap = p.swap; p.flags = fl;
    const b = p.baseline;
    if (b && b.hr && zl !== 2) { const r = p.history.slice(-3), h3 = avg(r, "hr"), t3 = avg(r, "body_temp"); p.swap = !!(h3 && Math.abs(h3 - b.hr) > 25 && (t3 == null || Math.abs(t3 - b.body_temp) > 0.6)); }
    if (fl.length && fl.join() !== old) ev("vitals_alert", v.worker_id, w ? w.zone_id : "-", fl.join("، "));
    if (p.swap && !oldSwap) ev("helmet_swap", v.worker_id, w ? w.zone_id : "-");
    return vsum(v.worker_id);
  }

  // scripted site activity so the page is alive for a visitor
  setTimeout(() => ev("zone_entry", "STATION", "Z-A"), 2500);
  setTimeout(() => ev("ack", "W-12", "Z-B"), 5000);
  setTimeout(() => ev("fall", "W-07", "Z-A"), 9000);
  setInterval(() => { const ids = Object.keys(S.workers); const w = S.workers[ids[Math.floor(Math.random() * ids.length)]]; if (zoneView(w.zone_id).level > 0) ev("ack", w.worker_id, w.zone_id); }, 30000);

  const J = (o, code) => new Response(JSON.stringify(o), { status: code || 200, headers: { "Content-Type": "application/json" } });
  const realFetch = window.fetch.bind(window);
  window.fetch = async function (input, init) {
    const url = typeof input === "string" ? input : input.url;
    if (!/\/(status-all|events|engineers?|command|worker|vitals|demo-fall|fall|event)\b/.test(url) || /\.(js|dxf|css)$/.test(url)) return realFetch(input, init);
    const u = new URL(url, location.href), p = u.pathname.replace(/^.*?(\/(status-all|events|engineers?|command|worker|vitals|demo-fall|fall|event))/, "$1");
    const body = init && init.body ? JSON.parse(init.body) : {};
    const m = (init && init.method || "GET").toUpperCase();
    if (p === "/status-all") return J({ zones: Object.fromEntries(Object.keys(S.zones).map(z => [z, zoneView(z)])), workers: Object.values(S.workers), vitals: Object.fromEntries(Object.keys(S.vitals).map(w => [w, vsum(w)])) });
    if (p === "/events") return J(S.events.slice(-(+u.searchParams.get("limit") || 20)).reverse());
    if (p === "/engineers") return J(S.engineers.map(e => ({ ...e, log: S.logs[e.eng_id] || [] })));
    if (p === "/engineer" && m === "POST") { const i = S.engineers.findIndex(e => e.eng_id === body.eng_id); const old = S.engineers[i]; const d = { on_site: true, phone: "", ...body, tasks: body.tasks && body.tasks.length ? body.tasks : old ? old.tasks : [] }; if (i >= 0) S.engineers[i] = d; else S.engineers.push(d); S.logs[d.eng_id] = S.logs[d.eng_id] || []; return J(d); }
    let mm;
    if ((mm = p.match(/^\/engineer\/([^/]+)\/log$/))) { const id = decodeURIComponent(mm[1]); const r = { ...body, time: hm() }; (S.logs[id] = S.logs[id] || []).push(r); return J(r); }
    if ((mm = p.match(/^\/engineer\/([^/]+)\/task$/))) { const e = S.engineers.find(x => x.eng_id === decodeURIComponent(mm[1])); if (e) e.tasks.push({ done: false, due: "", ...body }); return J(e || {}); }
    if ((mm = p.match(/^\/engineer\/([^/]+)\/task\/(\d+)\/toggle$/))) { const id = decodeURIComponent(mm[1]), e = S.engineers.find(x => x.eng_id === id), t = e && e.tasks[+mm[2]]; if (t) { t.done = !t.done; if (t.done) S.logs[id].push({ time: hm(), text: "أنجز: " + t.text, kind: "progress" }); } return J(e || {}); }
    if (p === "/command" && m === "POST") { const c = S.commands[body.zone_id] || { seq: 0 }; Object.assign(c, body); if (c.level === -1) c.level = null; c.seq++; S.commands[body.zone_id] = c; return J(c); }
    if (p === "/worker" && m === "POST") { S.workers[body.worker_id] = { ...S.workers[body.worker_id], ...body }; return J(S.workers[body.worker_id]); }
    if ((mm = p.match(/^\/demo-fall\/(.+)$/))) { const z = decodeURIComponent(mm[1]); const w = Object.values(S.workers).find(x => x.zone_id === z); setTimeout(() => ev("fall", w ? w.worker_id : "W-07", z), 3000); return J({ zone_id: z, queued: true }); }
    if ((p === "/fall" || p === "/event") && m === "POST") { ev(body.type || "fall", body.worker_id, body.zone_id); return J({ message: "received" }); }
    if (p === "/vitals" && m === "POST") return J(postVitals(body));
    if ((mm = p.match(/^\/vitals\/([^/]+)\/reset$/))) { delete S.vitals[decodeURIComponent(mm[1])]; return J({ reset: true }); }
    if ((mm = p.match(/^\/vitals\/([^/]+)$/))) { const id = decodeURIComponent(mm[1]); return J({ worker_id: id, ...(S.vitals[id] || { history: [], baseline: null, flags: [], swap: false }) }); }
    return J({ detail: "not in demo" }, 404);
  };
})();
