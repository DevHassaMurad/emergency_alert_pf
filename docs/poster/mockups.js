// ----------------------------------------------------------------------
// Small builders for Win32-style controls (positions match the C++ code)
// ----------------------------------------------------------------------
const esc = s => String(s).replace(/&/g,"&amp;").replace(/</g,"&lt;");
const title  = (x,y,t) => `<div class="w-title" style="left:${x}px;top:${y}px">${esc(t)}</div>`;
const label  = (x,y,t,extra="") => `<div class="w-label" style="left:${x}px;top:${y}px;${extra}">${esc(t)}</div>`;
const edit   = (x,y,w,v,o={}) => `<div class="w-edit ${o.ph?'ph':''} ${o.multi?'multi':''}" style="left:${x}px;top:${y}px;width:${w}px;${o.h?`height:${o.h}px;`:''}">${o.pw?'&#9679;'.repeat(v):esc(v)}</div>`;
const combo  = (x,y,w,v) => `<div class="w-combo" style="left:${x}px;top:${y}px;width:${w}px">${esc(v)}</div>`;
const btn    = (x,y,w,h,t,o={}) => `<div class="w-btn ${o.dis?'dis':''} ${o.def?'def':''}" style="left:${x}px;top:${y}px;width:${w}px;height:${h}px">${esc(t)}</div>`;
const check  = (x,y,t,on) => `<div class="w-check" style="left:${x}px;top:${y}px"><i class="${on?'on':''}">${on?'&#10003;':''}</i>${esc(t)}</div>`;
function listview(x,y,w,h,cols,rows,o={}) {
  let head = cols.map(c=>`<th style="width:${c[1]}px">${esc(c[0])}</th>`).join("");
  let body = rows.map((r,i)=>{
    let cls = (o.sel===i?'sel ':'') + (o.rowClass?o.rowClass(r,i):'');
    return `<tr class="${cls}">${r.map(c=>`<td>${esc(c)}</td>`).join("")}</tr>`;
  }).join("");
  return `<div class="lv" style="left:${x}px;top:${y}px;width:${w}px;height:${h}px"><table>${'<colgroup>'+cols.map(c=>`<col style="width:${c[1]}px">`).join('')+'</colgroup>'}<tr>${head}</tr>${body}</table></div>`;
}
// A window with a Windows 11 style title bar
function win(caption, w, h, inner) {
  return `<div class="win" style="width:${w}px;height:${h}px">
    <div class="titlebar"><div class="tico"></div><div class="ttl">${esc(caption)}</div>
      <div class="wb">&#8212;</div><div class="wb">&#9744;</div><div class="wb">&#10005;</div></div>
    <div class="client">${inner}</div></div>`;
}
// The main window: header bar, sidebar, and a content panel (1079 x 668)
const MODULES = ["Dashboard","Requests","Noise Monitor","Areas","Sensors","Units","Staff","Users","Activity Log"];
function mainWindow(active, content) {
  const W = 1280, H = 760, cw = W - 2;
  let nav = MODULES.map((m,i)=>`<div class="m-nav ${i===active?'active':''}" style="top:${16+i*42}px">${m}</div>`).join("");
  return win("MonitorEveryPart", W, H, `
    <div class="m-header"><div class="m-logo"></div><div class="m-brand">MonitorEveryPart</div>
      <div class="m-user" style="left:${cw-640}px;width:290px">Sara Ahmed  (Admin)</div>
      <div class="m-clock" style="left:${cw-340}px">Thu 10 Dec 2026&nbsp;&nbsp;14:32:08</div>
      ${btn(cw-110,14,90,32,"Logout")}</div>
    <div class="m-side">${nav}</div>
    <div class="m-content">${content}</div>`);
}
const CW = 1077, CH = 667;   // content panel size

// ---------------------------- DASHBOARD -------------------------------
function dashboardContent() {
  const kpis = [["Open Requests","5","#1A73E8"],["Critical Open","1","#D93025"],["Units Available","4 / 7","#1E8E3E"],
                ["Staff On Duty","6 / 10","#1F2933"],["Areas Over Limit","2 / 6","#D93025"],["Avg Response","7.4 min","#1F2933"]];
  const gap = 12, cardW = Math.floor((CW - 48 - 5*gap)/6);
  let cards = kpis.map((k,i)=>`<div class="kpi" style="left:${24+i*(cardW+gap)}px;top:64px;width:${cardW}px;height:84px">
      <div class="t">${k[0]}</div><div class="v" style="color:${k[2]}">${k[1]}</div></div>`).join("");
  // chart
  const bars = [["Downtown Market",68.4,65],["East Industrial",72.1,75],["Hospital Quarter",47.3,50],
                ["North Residential",49.0,55],["Riverside Housing",58.2,55],["University Campus",44.6,50]];
  const bx = 24, by = 164, bw = CW-48, bh = 232;
  const pl = bx+50, pr = bx+bw-16, pt = by+48, pb = by+bh-34, ph = pb-pt, max = 120;
  let svg = `<svg class="abs" style="left:0;top:0" width="${CW}" height="${CH}">`;
  for (let db=0; db<=max; db+=20) { const y = pb - db*ph/max;
    svg += `<line x1="${pl}" y1="${y}" x2="${pr}" y2="${y}" stroke="#E2E6EA"/>
            <text x="${pl-34}" y="${y+4}" font-size="13" fill="#6B7680" font-family="Segoe UI">${db}</text>`; }
  const slot = (pr-pl)/bars.length;
  bars.forEach((b,i)=>{ const sl = pl+i*slot, l = sl+slot/4, r = sl+slot-slot/4, top = pb - b[1]*ph/max;
    const col = b[1] > b[2] ? "#D93025" : (b[1] >= b[2]-5 ? "#E37400" : "#1E8E3E");
    const ly = pb - b[2]*ph/max;
    svg += `<rect x="${l}" y="${top}" width="${r-l}" height="${pb-top}" fill="${col}"/>
            <text x="${l}" y="${top-6}" font-size="13.3" font-weight="600" fill="#1F2933" font-family="Segoe UI Semibold, Segoe UI">${b[1].toFixed(1)}</text>
            <line x1="${sl+6}" y1="${ly}" x2="${sl+slot-6}" y2="${ly}" stroke="#D93025" stroke-width="2"/>
            <text x="${sl+slot/2}" y="${pb+20}" text-anchor="middle" font-size="13.3" fill="#1F2933" font-family="Segoe UI">${b[0]}</text>`; });
  svg += `</svg>`;
  const reqRows = [["REQ-0008","Noise Violation","Low","Riverside Housing","New","2026-12-10 14:29"],
                   ["REQ-0007","Fire Alarm","Critical","East Industrial","On Scene","2026-12-10 14:05"],
                   ["REQ-0006","Vehicle Collision","High","Downtown Market","Dispatched","2026-12-10 13:52"],
                   ["REQ-0005","Gunshot","High","North Residential","Dispatched","2026-12-10 13:40"],
                   ["REQ-0004","Medical","Medium","Hospital Quarter","New","2026-12-10 13:21"],
                   ["REQ-0003","Glass Break","Medium","Downtown Market","Resolved","2026-12-10 12:47"],
                   ["REQ-0002","Scream / Distress","High","Riverside Housing","Resolved","2026-12-10 11:58"],
                   ["REQ-0001","Explosion","Critical","East Industrial","False Alarm","2026-12-10 10:14"]];
  return title(24,14,"Dashboard") + btn(CW-124,16,100,30,"Refresh") + cards +
    `<div class="chartbox" style="left:${bx}px;top:${by}px;width:${bw}px;height:${bh}px"></div>` +
    `<div class="abs" style="left:${bx+14}px;top:${by+10}px;font-weight:600">Latest noise level by area (dB)&nbsp;&nbsp; - &nbsp;&nbsp;red line = current day limit</div>` +
    svg + `<div class="abs" style="left:24px;top:410px;font-weight:600">Latest 10 requests</div>` +
    listview(24,436,CW-48,CH-436-16,[["Request No",100],["Type",150],["Severity",90],["Area",170],["Status",110],["Created",150]],reqRows);
}

// ----------------------------- REQUESTS -------------------------------
function requestsContent(withDialog) {
  let x = 24, w = 240, y = 64, f = "";
  f += label(x,y,"Type") + combo(x,y+20,w,"Fire Alarm"); y += 54;
  f += label(x,y,"Severity") + combo(x,y+20,w,"Critical"); y += 54;
  f += label(x,y,"Area") + combo(x,y+20,w,"East Industrial"); y += 54;
  f += label(x,y,"Caller name") + edit(x,y+20,w,"Bilal Hussain"); y += 54;
  f += label(x,y,"Caller phone (digits only)") + edit(x,y+20,w,"03001234567"); y += 54;
  f += label(x,y,"Source") + combo(x,y+20,w,"Phone Call"); y += 54;
  f += label(x,y,"Description") + edit(x,y+20,w,"Smoke and alarm from warehouse 4, night shift workers outside.",{multi:true,h:64}); y += 96;
  f += btn(x,y,116,32,"Create Request") + btn(x+124,y,116,32,"Clear");
  const lx = 290, lw = CW-290-24;
  f += combo(lx,64,150,"All statuses") + edit(lx+160,64,220,"Search request no or area",{ph:true}) + btn(lx+390,63,90,28,"Search");
  const rows = [["REQ-0008","Noise Violation","Low","Riverside Housing","New","-","14:29"],
                ["REQ-0007","Fire Alarm","Critical","East Industrial","New","-","14:05"],
                ["REQ-0006","Vehicle Collision","High","Downtown Market","Dispatched","AMB-02","13:52"],
                ["REQ-0005","Gunshot","High","North Residential","Dispatched","POL-01","13:40"],
                ["REQ-0004","Medical","Medium","Hospital Quarter","On Scene","AMB-01","13:21"],
                ["REQ-0003","Glass Break","Medium","Downtown Market","Resolved","POL-02","12:47"],
                ["REQ-0002","Scream / Distress","High","Riverside Housing","Resolved","POL-03","11:58"],
                ["REQ-0001","Explosion","Critical","East Industrial","False Alarm","FIRE-02","10:14"]]
                .map(r=>[r[0],r[1],r[2],r[3],r[4],r[5],"2026-12-10 "+r[6]]);
  f += listview(lx,100,lw,CH-100-112,[["Request No",90],["Type",130],["Severity",70],["Area",140],["Status",90],["Unit",70],["Created",120]],rows,{sel:1});
  f += `<div class="abs" style="left:${lx}px;top:${CH-104}px;width:${lw}px;line-height:1.45">Caller: Bilal Hussain (03001234567)&nbsp;&nbsp; Source: Phone Call&nbsp;&nbsp; Dispatched: -&nbsp;&nbsp; On scene: -&nbsp;&nbsp; Closed: -<br>Smoke and alarm from warehouse 4, night shift workers outside.</div>`;
  ["Dispatch Unit","Mark On Scene","Resolve","False Alarm"].forEach((t,i)=>{ f += btn(lx+i*136,CH-48,126,32,t,{dis:i===1}); });
  f = title(24,16,"Emergency Requests") + f;
  if (withDialog) {
    const units = [["FIRE-01","Fire","East Industrial","FTR-2210"],["FIRE-02","Fire","Downtown Market","FTR-2211"],
                   ["AMB-01","Ambulance","Hospital Quarter","AMB-4471"],["POL-02","Police","Riverside Housing","POL-7802"],
                   ["POL-03","Police","University Campus","POL-7803"]];
    const d = title(20,12,"Dispatch Unit") + label(20,50,"Request REQ-0007 (Fire Alarm).  Recommended unit type: Fire") +
              label(20,80,"Available units") +
              listview(20,102,520,200,[["Unit",90],["Type",100],["Base Area",190],["Vehicle",110]],units,{sel:0}) +
              btn(300,316,115,32,"Dispatch",{def:true}) + btn(425,316,115,32,"Cancel");
    f += `<div class="abs" style="left:${(CW-576)/2+40}px;top:${(CH-400)/2-30}px">${win("Dispatch Unit",576,400,d)}</div>`;
  }
  return f;
}

// --------------------------- NOISE MONITOR ----------------------------
function noiseContent() {
  let x = 24, w = 240, y = 64, f = title(24,16,"Noise Monitor");
  f += label(x,y,"Sensor") + combo(x,y+20,w,"SN-010 - Riverside Housing (Online)"); y += 54;
  f += label(x,y,"Noise level (dB, 20-140)") + edit(x,y+20,w,"",{}); y += 60;
  f += btn(x,y,w,32,"Save Reading"); y += 64;
  f += label(x,y,"Simulation") + btn(x,y+22,w,32,"Stop Simulation");
  f += `<div class="abs" style="left:${x}px;top:${y+62}px;width:${w}px;line-height:1.4">Running. Auto-created request(s): <b style="color:#D93025">REQ-0008</b></div>`;
  f += `<div class="abs" style="left:${x}px;top:${y+130}px;width:${w}px;line-height:1.4">Day limits apply now (06:00 - 22:00).</div>`;
  const lx = 290;
  f += label(lx,68,"Latest 50 readings (violations in red)") + btn(lx+330,62,90,28,"Refresh");
  const data = [["14:32:08","SN-010","Riverside Housing","Residential","61.8",1],["14:32:08","SN-008","Downtown Market","Commercial","63.2",0],
    ["14:32:08","SN-007","Downtown Market","Commercial","68.4",1],["14:32:08","SN-006","East Industrial","Industrial","72.1",0],
    ["14:32:08","SN-005","East Industrial","Industrial","66.9",0],["14:32:08","SN-004","Hospital Quarter","Silence Zone","47.3",0],
    ["14:32:08","SN-003","Hospital Quarter","Silence Zone","52.6",1],["14:32:08","SN-002","North Residential","Residential","49.0",0],
    ["14:32:08","SN-001","North Residential","Residential","44.2",0],["14:32:05","SN-010","Riverside Housing","Residential","58.2",1],
    ["14:32:05","SN-008","Downtown Market","Commercial","59.7",0],["14:32:05","SN-007","Downtown Market","Commercial","61.5",0],
    ["14:32:05","SN-006","East Industrial","Industrial","77.4",1],["14:32:05","SN-005","East Industrial","Industrial","69.0",0],
    ["14:32:05","SN-004","Hospital Quarter","Silence Zone","43.1",0],["14:32:05","SN-003","Hospital Quarter","Silence Zone","45.8",0],
    ["14:32:05","SN-002","North Residential","Residential","51.2",0],["14:32:05","SN-001","North Residential","Residential","47.6",0],
    ["14:32:02","SN-010","Riverside Housing","Residential","71.9",1],["14:32:02","SN-008","Downtown Market","Commercial","64.3",0],
    ["14:32:02","SN-007","Downtown Market","Commercial","57.2",0],["14:32:02","SN-006","East Industrial","Industrial","70.5",0],
    ["14:32:02","SN-005","East Industrial","Industrial","73.8",0],["14:32:02","SN-004","Hospital Quarter","Silence Zone","49.9",0],
    ["14:32:02","SN-003","Hospital Quarter","Silence Zone","44.0",0]];
  const rows = data.map(r=>["2026-12-10 "+r[0],r[1],r[2],r[3],r[4],r[5]?"YES":"no"]);
  f += listview(lx,100,CW-lx-24,CH-100-20,[["Recorded At",150],["Sensor",80],["Area",160],["Area Type",110],["Level (dB)",80],["Violation",80]],
                rows,{rowClass:(r)=>r[5]==="YES"?"viol":""});
  return f;
}

// ------------------------------ UNITS ---------------------------------
function unitsContent() {
  let x = 24, w = 240, y = 64, f = title(24,16,"Response Units");
  f += label(x,y,"Unit code") + edit(x,y+20,w,"POL-02"); y += 54;
  f += label(x,y,"Unit type") + combo(x,y+20,w,"Police"); y += 54;
  f += label(x,y,"Base area") + combo(x,y+20,w,"Riverside Housing"); y += 54;
  f += label(x,y,"Vehicle number") + edit(x,y+20,w,"POL-7802"); y += 54;
  f += label(x,y,"Status") + combo(x,y+20,w,"Available"); y += 64;
  f += btn(x,y,116,32,"Save") + btn(x+124,y,116,32,"Update") + btn(x,y+40,116,32,"Delete") + btn(x+124,y+40,116,32,"Clear");
  const rows = [["AMB-01","Ambulance","Hospital Quarter","AMB-4471","On Scene"],["AMB-02","Ambulance","North Residential","AMB-4472","Dispatched"],
                ["FIRE-01","Fire","East Industrial","FTR-2210","Available"],["FIRE-02","Fire","Downtown Market","FTR-2211","Available"],
                ["POL-01","Police","Downtown Market","POL-7801","Dispatched"],["POL-02","Police","Riverside Housing","POL-7802","Available"],
                ["POL-03","Police","University Campus","POL-7803","Available"]];
  f += listview(290,64,CW-290-24,CH-64-20,[["Unit Code",100],["Type",100],["Base Area",180],["Vehicle No",110],["Status",120]],rows,{sel:5});
  return f;
}

// --------------------------- ACTIVITY LOG -----------------------------
function logsContent() {
  let f = title(24,16,"Activity Log") + label(24,68,"Filter by user:") + combo(128,64,220,"All users") + btn(360,63,90,28,"Refresh");
  const rows = [["14:32:08","sara.admin","Create Request","REQ-0008 created automatically by sensor SN-010"],
    ["14:30:41","sara.admin","Simulation","Noise simulation started"],
    ["14:22:15","ali_ops","Status Change","REQ-0007: Dispatched -> On Scene"],
    ["14:08:02","ali_ops","Dispatch","FIRE-01 dispatched to REQ-0007"],
    ["14:05:33","ali_ops","Create Request","REQ-0007 Fire Alarm (Critical) in East Industrial"],
    ["13:58:10","sara.admin","Create Unit","Unit POL-03 (Police) created"],
    ["13:54:47","sara.admin","Update Area","Area 'Hospital Quarter' updated"],
    ["13:40:19","ali_ops","Dispatch","POL-01 dispatched to REQ-0005"],
    ["13:12:06","-","Login Failed","Wrong password for: ali_ops"],
    ["13:11:40","ali_ops","Login","Ali Raza logged in as Operator"],
    ["12:47:55","ali_ops","Status Change","REQ-0003: On Scene -> Resolved"],
    ["11:02:31","sara.admin","Create User","User 'ali_ops' created as Operator"],
    ["10:58:12","sara.admin","Login","Sara Ahmed logged in as Admin"],
    ["10:55:03","-","Create User","First admin 'sara.admin' created during setup"]].map(r=>["2026-12-10 "+r[0],r[1],r[2],r[3]]);
  f += listview(24,104,CW-48,CH-104-20,[["Time",150],["User",110],["Action",130],["Details",480]],rows);
  return f;
}

// ------------------------------ LOGIN ---------------------------------
function loginWindow() {
  const c = title(40,28,"MonitorEveryPart") + label(40,66,"Smart Emergency Response & Noise Monitoring","color:#6B7680") +
    label(40,110,"Username") + edit(40,132,340,"sara.admin",{h:28}) +
    label(40,172,"Password") + edit(40,194,340,10,{pw:true,h:28}) +
    btn(40,244,340,34,"Login",{def:true}) +
    label(40,290,"Too many failed attempts. Please wait 30 seconds.","color:#D93025;display:none");
  return win("MonitorEveryPart - Login", 440, 400, c);
}

// ---------------------------- SCREEN MAP ------------------------------
const SCREENS = {
  dashboard: () => mainWindow(0, dashboardContent()),
  requests:  () => mainWindow(1, requestsContent(false)),
  dispatch:  () => mainWindow(1, requestsContent(true)),
  noise:     () => mainWindow(2, noiseContent()),
  units:     () => mainWindow(5, unitsContent()),
  logs:      () => mainWindow(8, logsContent()),
  login:     () => loginWindow()
};
const z = (html, zoom) => `<div style="zoom:${zoom}">${html}</div>`;

// ------------------------------ ICONS ---------------------------------
const ICON = {
  wave: c => `<svg viewBox="0 0 24 24" fill="none" stroke="${c}" stroke-width="2.2" stroke-linecap="round"><path d="M2 12h3l2-6 4 12 3-9 2 3h6"/></svg>`,
  siren: c => `<svg viewBox="0 0 24 24" fill="none" stroke="${c}" stroke-width="2.2" stroke-linecap="round"><path d="M6 18v-6a6 6 0 0 1 12 0v6M4 18h16v3H4zM12 2v2M4.2 5.2l1.4 1.4M19.8 5.2l-1.4 1.4"/></svg>`,
  truck: c => `<svg viewBox="0 0 24 24" fill="none" stroke="${c}" stroke-width="2.2" stroke-linecap="round" stroke-linejoin="round"><path d="M3 6h11v10H3zM14 10h4l3 3v3h-7"/><circle cx="7" cy="18" r="2"/><circle cx="17" cy="18" r="2"/></svg>`,
  lock: c => `<svg viewBox="0 0 24 24" fill="none" stroke="${c}" stroke-width="2.2" stroke-linecap="round"><rect x="4" y="11" width="16" height="10" rx="2"/><path d="M8 11V7a4 4 0 0 1 8 0v4"/></svg>`,
  flow: c => `<svg viewBox="0 0 24 24" fill="none" stroke="${c}" stroke-width="2.2" stroke-linecap="round"><circle cx="5" cy="6" r="2.5"/><circle cx="19" cy="6" r="2.5"/><circle cx="12" cy="18" r="2.5"/><path d="M7.5 6h9M6 8.3l4.8 7.6M18 8.3l-4.8 7.6"/></svg>`,
  users: c => `<svg viewBox="0 0 24 24" fill="none" stroke="${c}" stroke-width="2.2" stroke-linecap="round"><circle cx="9" cy="8" r="3.5"/><path d="M2.5 20a6.5 6.5 0 0 1 13 0M16 4.5a3.5 3.5 0 0 1 0 7M18 14.5a6.5 6.5 0 0 1 3.5 5.5"/></svg>`
};
