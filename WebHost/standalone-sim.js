(() => {
  'use strict';

  const DEG = Math.PI / 180;
  const RAD = 180 / Math.PI;
  const clamp = (v, lo, hi) => Math.max(lo, Math.min(hi, v));
  const lerp = (a, b, t) => a + (b - a) * t;
  const smoothstep = t => { const x = clamp(t, 0, 1); return x * x * (3 - 2 * x); };
  const normAngle = a => { let x = a % 360; if (x > 180) x -= 360; if (x <= -180) x += 360; return x; };

  function quatFromYawPitchRoll(pitchDeg, yawDeg, rollDeg) {
    const cy = Math.cos(yawDeg * DEG * 0.5), sy = Math.sin(yawDeg * DEG * 0.5);
    const cp = Math.cos(-pitchDeg * DEG * 0.5), sp = Math.sin(-pitchDeg * DEG * 0.5);
    const cr = Math.cos(rollDeg * DEG * 0.5), sr = Math.sin(rollDeg * DEG * 0.5);
    const qy = [0, 0, sy, cy], qp = [0, sp, 0, cp], qr = [sr, 0, 0, cr];
    const mul = (a, b) => [
      a[3]*b[0] + a[0]*b[3] + a[1]*b[2] - a[2]*b[1],
      a[3]*b[1] - a[0]*b[2] + a[1]*b[3] + a[2]*b[0],
      a[3]*b[2] + a[0]*b[1] - a[1]*b[0] + a[2]*b[3],
      a[3]*b[3] - a[0]*b[0] - a[1]*b[1] - a[2]*b[2]
    ];
    return mul(mul(qy, qp), qr);
  }

  function quatRotate(q, v) {
    const tx = 2 * (q[1] * v[2] - q[2] * v[1]);
    const ty = 2 * (q[2] * v[0] - q[0] * v[2]);
    const tz = 2 * (q[0] * v[1] - q[1] * v[0]);
    return [
      v[0] + q[3] * tx + (q[1] * tz - q[2] * ty),
      v[1] + q[3] * ty + (q[2] * tx - q[0] * tz),
      v[2] + q[3] * tz + (q[0] * ty - q[1] * tx)
    ];
  }

  function fmtTime(sec) {
    if (!sec || sec <= 0) return '00:00.000';
    const ms = Math.round(sec * 1000);
    const m = Math.floor(ms / 60000);
    const s = Math.floor((ms % 60000) / 1000);
    const r = ms % 1000;
    return `${String(m).padStart(2, '0')}:${String(s).padStart(2, '0')}.${String(r).padStart(3, '0')}`;
  }

  const CATALOG = [
    {
      id: 'supercar_apex_v10', name: 'Apex V10 GT', manufacturer: 'Apex Motors', class: 'Supercar',
      price: 185000, owned: true, hp: 630, torque: 600, weight: 1420, topSpeed: 332, zeroTo100: 3.1, pi: 815,
      length: 4.54, width: 1.96, height: 1.19, wheelbase: 2.67, trackWidth: 1.66, frontBias: 0.44, tireR: 0.34,
      redline: 8500, idle: 950, gears: [3.35, 2.28, 1.66, 1.28, 1.03, 0.85, 0.72], finalDrive: 3.85,
      hasTurbo: false, maxBoost: 0, maxSteerDeg: 34, grip: 1.24, driftRet: 0.74, noseSlope: 0.42, cabinScale: 1.0,
      paint: [0.90, 0.14, 0.12, 1.0], finish: 0
    },
    {
      id: 'hypercar_valkyrie_x1', name: 'Valkyrie X1', manufacturer: 'Nordic Hyperworks', class: 'Hypercar',
      price: 480000, owned: false, hp: 1180, torque: 920, weight: 1280, topSpeed: 412, zeroTo100: 2.2, pi: 975,
      length: 4.68, width: 2.02, height: 1.12, wheelbase: 2.74, trackWidth: 1.72, frontBias: 0.45, tireR: 0.35,
      redline: 8900, idle: 1000, gears: [3.25, 2.24, 1.68, 1.32, 1.06, 0.88, 0.74, 0.62], finalDrive: 3.55,
      hasTurbo: true, maxBoost: 1.65, maxSteerDeg: 32, grip: 1.36, driftRet: 0.78, noseSlope: 0.48, cabinScale: 1.0,
      paint: [0.10, 0.56, 0.96, 1.0], finish: 3
    },
    {
      id: 'sports_kurogane_rs', name: 'Kurogane RS', manufacturer: 'Kurogane Dynamics', class: 'Sports Car',
      price: 82000, owned: true, hp: 480, torque: 465, weight: 1310, topSpeed: 298, zeroTo100: 3.8, pi: 710,
      length: 4.38, width: 1.84, height: 1.27, wheelbase: 2.57, trackWidth: 1.58, frontBias: 0.51, tireR: 0.325,
      redline: 7900, idle: 850, gears: [3.55, 2.32, 1.65, 1.24, 0.98, 0.78], finalDrive: 4.10,
      hasTurbo: false, maxBoost: 0, maxSteerDeg: 37, grip: 1.15, driftRet: 0.74, noseSlope: 0.35, cabinScale: 1.05,
      paint: [0.96, 0.76, 0.12, 1.0], finish: 0
    },
    {
      id: 'muscle_ironclad_v8', name: 'Ironclad V8 Hellcat', manufacturer: 'Ironclad Detroit', class: 'Muscle Car',
      price: 95000, owned: true, hp: 797, torque: 920, weight: 1860, topSpeed: 318, zeroTo100: 3.5, pi: 760,
      length: 4.88, width: 1.98, height: 1.36, wheelbase: 2.94, trackWidth: 1.67, frontBias: 0.55, tireR: 0.355,
      redline: 6500, idle: 750, gears: [3.75, 2.36, 1.62, 1.21, 0.96, 0.75], finalDrive: 3.45,
      hasTurbo: true, maxBoost: 0.95, maxSteerDeg: 35, grip: 1.10, driftRet: 0.68, noseSlope: 0.22, cabinScale: 1.12,
      paint: [0.16, 0.17, 0.20, 1.0], finish: 1
    },
    {
      id: 'drift_sakura_s15', name: 'Sakura S15 Spec-D', manufacturer: 'Sakura Tuning', class: 'Drift Car',
      price: 112000, owned: true, hp: 560, torque: 540, weight: 1235, topSpeed: 288, zeroTo100: 3.6, pi: 745,
      length: 4.44, width: 1.88, height: 1.26, wheelbase: 2.53, trackWidth: 1.62, frontBias: 0.53, tireR: 0.32,
      redline: 8000, idle: 1050, gears: [3.40, 2.25, 1.58, 1.22, 1.00, 0.84], finalDrive: 4.30,
      hasTurbo: true, maxBoost: 1.55, maxSteerDeg: 58, grip: 1.12, driftRet: 0.86, noseSlope: 0.35, cabinScale: 1.0,
      paint: [0.96, 0.34, 0.62, 1.0], finish: 0
    },
    {
      id: 'racing_lemans_lmpr', name: 'LeMans LMP-R', manufacturer: 'Apex Motorsport', class: 'Racing Car',
      price: 360000, owned: false, hp: 920, torque: 705, weight: 960, topSpeed: 378, zeroTo100: 2.4, pi: 945,
      length: 4.72, width: 1.99, height: 1.04, wheelbase: 2.86, trackWidth: 1.70, frontBias: 0.45, tireR: 0.34,
      redline: 9300, idle: 1400, gears: [3.18, 2.25, 1.70, 1.35, 1.11, 0.94, 0.80], finalDrive: 3.65,
      hasTurbo: true, maxBoost: 1.45, maxSteerDeg: 30, grip: 1.48, driftRet: 0.66, noseSlope: 0.52, cabinScale: 0.88,
      paint: [0.96, 0.96, 0.99, 1.0], finish: 0
    }
  ];

  // ---- Open-World Regions, Roads & Race Modes ----
  const TRACK_HW = 11.5;
  const CENTERLINE = [];
  for (let i = 0; i < 160; i++) {
    const t = (2 * Math.PI * i) / 160;
    CENTERLINE.push([
      260 * Math.sin(t) + 45 * Math.sin(2 * t),
      175 * (1 - Math.cos(t)) + 32 * Math.sin(3 * t),
      0
    ]);
  }
  const CHECKPOINTS = [];
  for (let c = 0; c < 10; c++) {
    const idx = Math.floor((c * CENTERLINE.length) / 10);
    const nxt = (idx + 1) % CENTERLINE.length;
    const dx = CENTERLINE[nxt][0] - CENTERLINE[idx][0];
    const dy = CENTERLINE[nxt][1] - CENTERLINE[idx][1];
    const len = Math.hypot(dx, dy) || 1;
    CHECKPOINTS.push({ index: c, pos: CENTERLINE[idx], dir: [dx / len, dy / len, 0] });
  }

  // Secondary Open-World Roads (Cross-map Highway & Mountain Loop)
  const WORLD_ROADS = [
    CENTERLINE,
    // East-West Horizon Boulevard
    [[-340, 175, 0], [-180, 175, 0], [0, 175, 0], [180, 175, 0], [340, 175, 0]],
    // North-South Coastal Highway
    [[0, -60, 0], [0, 80, 0], [0, 175, 0], [0, 310, 0], [0, 420, 0]]
  ];

  const WORLD_REGIONS = [
    { id: 'circuit', name: 'Apex Grand Circuit', type: 'Circuit Race', pos: [0, 0, 0], desc: '3-Lap FIA circuit vs 5 rivals' },
    { id: 'downtown', name: 'Downtown Horizon', type: 'Sprint Race', pos: [260, 175, 0], desc: 'High-speed city sprint' },
    { id: 'docks', name: 'Sakura Drift Docks', type: 'Drift Challenge', pos: [-260, 175, 0], desc: 'Wide drift pads & hairpins' },
    { id: 'alpine', name: 'Alpine Pass', type: 'Time Trial', pos: [0, 350, 0], desc: 'Solo hotlap precision run' },
    { id: 'coastal', name: 'Coastal Highway', type: 'Open World Free Roam', pos: [0, 175, 0], desc: 'Explore open map & weather' }
  ];

  const WEATHER_PRESETS = {
    Clear: { grip: 1.00, wetness: 0.0, fog: 0.0008, rain: 0, snow: 0 },
    LightRain: { grip: 0.78, wetness: 0.65, fog: 0.0018, rain: 140, snow: 0 },
    Thunderstorm: { grip: 0.64, wetness: 0.95, fog: 0.0028, rain: 260, snow: 0 },
    Snow: { grip: 0.48, wetness: 0.35, fog: 0.0025, rain: 0, snow: 200 },
    Fog: { grip: 0.88, wetness: 0.25, fog: 0.0052, rain: 0, snow: 0 }
  };

  // ---- Smooth Lofted Procedural Car Geometry (curved profiles instead of boxy blocks) ----
  function pushQuadSmooth(verts, norms, tris, p0, p1, p2, p3) {
    const ux = p1[0] - p0[0], uy = p1[1] - p0[1], uz = p1[2] - p0[2];
    const vx = p3[0] - p0[0], vy = p3[1] - p0[1], vz = p3[2] - p0[2];
    let nx = uy * vz - uz * vy, ny = uz * vx - ux * vz, nz = ux * vy - uy * vx;
    const len = Math.hypot(nx, ny, nz) || 1;
    nx /= len; ny /= len; nz /= len;
    const b = verts.length / 3;
    verts.push(...p0, ...p1, ...p2, ...p3);
    for (let i = 0; i < 4; i++) norms.push(nx, ny, nz);
    tris.push(b, b + 1, b + 2, b, b + 2, b + 3);
  }

  function addBox(verts, norms, tris, cx, cy, cz, hx, hy, hz) {
    const x0 = cx - hx, x1 = cx + hx, y0 = cy - hy, y1 = cy + hy, z0 = cz - hz, z1 = cz + hz;
    const q = (p0, p1, p2, p3, n) => {
      const b = verts.length / 3;
      verts.push(...p0, ...p1, ...p2, ...p3);
      for (let i = 0; i < 4; i++) norms.push(...n);
      tris.push(b, b + 1, b + 2, b, b + 2, b + 3);
    };
    q([x1,y0,z0],[x1,y1,z0],[x1,y1,z1],[x1,y0,z1],[1,0,0]);
    q([x0,y1,z0],[x0,y0,z0],[x0,y0,z1],[x0,y1,z1],[-1,0,0]);
    q([x0,y0,z0],[x1,y0,z0],[x1,y0,z1],[x0,y0,z1],[0,-1,0]);
    q([x1,y1,z0],[x0,y1,z0],[x0,y1,z1],[x1,y1,z1],[0,1,0]);
    q([x0,y0,z1],[x1,y0,z1],[x1,y1,z1],[x0,y1,z1],[0,0,1]);
    q([x0,y1,z0],[x1,y1,z0],[x1,y0,z0],[x0,y0,z0],[0,0,-1]);
  }

  function addCyl(verts, norms, tris, cx, cy, cz, r, w, segs, axis) {
    const base = verts.length / 3;
    const hw = w * 0.5;
    for (let i = 0; i <= segs; i++) {
      const ang = (i / segs) * Math.PI * 2;
      const c = Math.cos(ang), s = Math.sin(ang);
      if (axis === 0) {
        verts.push(cx - hw, cy + c * r, cz + s * r, cx + hw, cy + c * r, cz + s * r);
        norms.push(0, c, s, 0, c, s);
      } else {
        verts.push(cx + c * r, cy - hw, cz + s * r, cx + c * r, cy + hw, cz + s * r);
        norms.push(c, 0, s, c, 0, s);
      }
    }
    for (let i = 0; i < segs; i++) {
      const a = base + i * 2, b = a + 1, c = a + 2, d = a + 3;
      tris.push(a, c, b, b, c, d);
    }
  }

  function buildLoftedHull(verts, norms, tris, stations) {
    // Each station: { x, wLow, wMid, wTop, zBot, zMid, zTop }
    const ringOf = s => [
      [s.x, -s.wLow, s.zBot],
      [s.x, -s.wMid, s.zMid],
      [s.x, -s.wTop, s.zTop],
      [s.x,  s.wTop, s.zTop],
      [s.x,  s.wMid, s.zMid],
      [s.x,  s.wLow, s.zBot]
    ];
    for (let i = 0; i + 1 < stations.length; i++) {
      const r0 = ringOf(stations[i]);
      const r1 = ringOf(stations[i + 1]);
      for (let k = 0; k < r0.length; k++) {
        const kn = (k + 1) % r0.length;
        pushQuadSmooth(verts, norms, tris, r0[k], r1[k], r1[kn], r0[kn]);
      }
    }
    // Front & rear endcaps
    const f = ringOf(stations[0]);
    pushQuadSmooth(verts, norms, tris, f[0], f[5], f[4], f[1]);
    pushQuadSmooth(verts, norms, tris, f[1], f[4], f[3], f[2]);
    const b = ringOf(stations[stations.length - 1]);
    pushQuadSmooth(verts, norms, tris, b[1], b[4], b[5], b[0]);
    pushQuadSmooth(verts, norms, tris, b[2], b[3], b[4], b[1]);
  }

  function buildVehicleMeshPayload(car, prof, meshVersion) {
    const hl = car.length * 0.5, hw = car.width * 0.5, h = car.height;
    const zBase = car.tireR * 0.48 + (prof.rideHeightMm || 0) * 0.001;
    const sections = [];
    const mkSec = section => ({ section, verts: [], norms: [], tris: [] });

    // Sculpted 9-station aerodynamic lower body + sculpted greenhouse
    const body = mkSec(0);
    const wide = prof.bodyKit === 2 ? 1.07 : 1.0;
    const noseDrop = car.noseSlope * 0.16;
    buildLoftedHull(body.verts, body.norms, body.tris, [
      { x:  hl * 1.02, wLow: hw * 0.78 * wide, wMid: hw * 0.84 * wide, wTop: hw * 0.68, zBot: zBase + 0.05, zMid: zBase + h * (0.26 - noseDrop), zTop: zBase + h * (0.34 - noseDrop) },
      { x:  hl * 0.76, wLow: hw * 0.92 * wide, wMid: hw * 0.98 * wide, wTop: hw * 0.82, zBot: zBase + 0.04, zMid: zBase + h * 0.44, zTop: zBase + h * 0.49 },
      { x:  hl * 0.42, wLow: hw * 0.95 * wide, wMid: hw * 0.99 * wide, wTop: hw * 0.84, zBot: zBase + 0.04, zMid: zBase + h * 0.50, zTop: zBase + h * 0.56 },
      { x:  hl * 0.05, wLow: hw * 0.92,        wMid: hw * 0.95,        wTop: hw * 0.85, zBot: zBase + 0.04, zMid: zBase + h * 0.48, zTop: zBase + h * 0.55 },
      { x: -hl * 0.45, wLow: hw * 0.96 * wide, wMid: hw * 1.01 * wide, wTop: hw * 0.86, zBot: zBase + 0.04, zMid: zBase + h * 0.53, zTop: zBase + h * 0.59 },
      { x: -hl * 0.82, wLow: hw * 0.92 * wide, wMid: hw * 0.96 * wide, wTop: hw * 0.82, zBot: zBase + 0.06, zMid: zBase + h * 0.52, zTop: zBase + h * 0.57 },
      { x: -hl * 1.01, wLow: hw * 0.82 * wide, wMid: hw * 0.88 * wide, wTop: hw * 0.76, zBot: zBase + 0.12, zMid: zBase + h * 0.47, zTop: zBase + h * 0.52 }
    ]);
    // Sculpted Cabin Roof & Fastback Pillars
    buildLoftedHull(body.verts, body.norms, body.tris, [
      { x:  hl * 0.28, wLow: hw * 0.78, wMid: hw * 0.74, wTop: hw * 0.68, zBot: zBase + h * 0.54, zMid: zBase + h * 0.66 * car.cabinScale, zTop: zBase + h * 0.72 * car.cabinScale },
      { x:  hl * 0.04, wLow: hw * 0.76, wMid: hw * 0.70, wTop: hw * 0.60, zBot: zBase + h * 0.55, zMid: zBase + h * 0.86 * car.cabinScale, zTop: zBase + h * 0.92 * car.cabinScale },
      { x: -hl * 0.36, wLow: hw * 0.76, wMid: hw * 0.70, wTop: hw * 0.58, zBot: zBase + h * 0.55, zMid: zBase + h * 0.84 * car.cabinScale, zTop: zBase + h * 0.90 * car.cabinScale },
      { x: -hl * 0.76, wLow: hw * 0.78, wMid: hw * 0.72, wTop: hw * 0.62, zBot: zBase + h * 0.54, zMid: zBase + h * 0.60 * car.cabinScale, zTop: zBase + h * 0.63 * car.cabinScale }
    ]);
    // Side mirrors
    addBox(body.verts, body.norms, body.tris, hl * 0.22, -hw * 0.94, zBase + h * 0.58, 0.08, 0.12, 0.045);
    addBox(body.verts, body.norms, body.tris, hl * 0.22,  hw * 0.94, zBase + h * 0.58, 0.08, 0.12, 0.045);
    sections.push(body);

    // Swept Windshield & Side Glass
    const glass = mkSec(1);
    buildLoftedHull(glass.verts, glass.norms, glass.tris, [
      { x:  hl * 0.42, wLow: hw * 0.77, wMid: hw * 0.73, wTop: hw * 0.66, zBot: zBase + h * 0.53, zMid: zBase + h * 0.62 * car.cabinScale, zTop: zBase + h * 0.66 * car.cabinScale },
      { x:  hl * 0.06, wLow: hw * 0.78, wMid: hw * 0.72, wTop: hw * 0.61, zBot: zBase + h * 0.55, zMid: zBase + h * 0.83 * car.cabinScale, zTop: zBase + h * 0.88 * car.cabinScale },
      { x: -hl * 0.34, wLow: hw * 0.78, wMid: hw * 0.72, wTop: hw * 0.60, zBot: zBase + h * 0.55, zMid: zBase + h * 0.81 * car.cabinScale, zTop: zBase + h * 0.86 * car.cabinScale },
      { x: -hl * 0.68, wLow: hw * 0.76, wMid: hw * 0.70, wTop: hw * 0.61, zBot: zBase + h * 0.54, zMid: zBase + h * 0.62 * car.cabinScale, zTop: zBase + h * 0.65 * car.cabinScale }
    ]);
    sections.push(glass);

    const interior = mkSec(2);
    addBox(interior.verts, interior.norms, interior.tris, -0.15, 0, zBase + 0.16, 0.88, hw * 0.70, 0.04);
    addBox(interior.verts, interior.norms, interior.tris, 0.52, 0, zBase + h * 0.44, 0.22, hw * 0.68, 0.14);
    addBox(interior.verts, interior.norms, interior.tris, 0.05, 0, zBase + 0.34, 0.58, 0.12, 0.14);
    sections.push(interior);

    const seats = mkSec(4);
    for (const sy of [-0.36, 0.36]) {
      addBox(seats.verts, seats.norms, seats.tris, -0.16, sy, zBase + 0.26, 0.24, 0.21, 0.06);
      addBox(seats.verts, seats.norms, seats.tris, -0.36, sy, zBase + 0.55, 0.06, 0.20, 0.28);
    }
    sections.push(seats);

    if (prof.bodyKit > 0) {
      const kit = mkSec(5);
      const reach = prof.bodyKit === 3 ? 0.16 : 0.10;
      addBox(kit.verts, kit.norms, kit.tris, hl + reach * 0.5, 0, zBase + 0.04, reach, hw * 0.96, 0.025);
      addBox(kit.verts, kit.norms, kit.tris, 0, -hw * 0.98 * wide, zBase + 0.05, car.wheelbase * 0.38, 0.07, 0.025);
      addBox(kit.verts, kit.norms, kit.tris, 0,  hw * 0.98 * wide, zBase + 0.05, car.wheelbase * 0.38, 0.07, 0.025);
      addBox(kit.verts, kit.norms, kit.tris, -hl - 0.05, 0, zBase + 0.09, 0.12, hw * 0.80, 0.05);
      sections.push(kit);
    }

    if (prof.spoiler > 0) {
      const wing = mkSec(6);
      if (prof.spoiler === 1) {
        addBox(wing.verts, wing.norms, wing.tris, -hl * 0.95, 0, zBase + h * 0.56, 0.09, hw * 0.82, 0.03);
      } else {
        const wz = zBase + h * (prof.spoiler === 3 ? 0.92 : 0.82);
        addBox(wing.verts, wing.norms, wing.tris, -hl * 0.96, 0, wz, 0.17, hw * 0.96, 0.022);
        addBox(wing.verts, wing.norms, wing.tris, -hl * 0.96, -hw * 0.96, wz, 0.19, 0.015, 0.11);
        addBox(wing.verts, wing.norms, wing.tris, -hl * 0.96,  hw * 0.96, wz, 0.19, 0.015, 0.11);
        addBox(wing.verts, wing.norms, wing.tris, -hl * 0.90, -0.34, (wz + zBase + h * 0.50) * 0.5, 0.06, 0.018, 0.18);
        addBox(wing.verts, wing.norms, wing.tris, -hl * 0.90,  0.34, (wz + zBase + h * 0.50) * 0.5, 0.06, 0.018, 0.18);
      }
      sections.push(wing);
    }

    const exhaust = mkSec(7);
    const tips = [];
    const addTip = y => {
      addCyl(exhaust.verts, exhaust.norms, exhaust.tris, -hl - 0.02, y, zBase + 0.14, 0.048, 0.12, 12, 0);
      tips.push([-hl - 0.08, y, zBase + 0.14]);
    };
    if (prof.exhaust === 0) addTip(-0.52);
    else if (prof.exhaust === 1) { addTip(-0.56); addTip(0.56); }
    else if (prof.exhaust === 2) { addTip(-0.62); addTip(-0.50); addTip(0.50); addTip(0.62); }
    else { addTip(-0.08); addTip(0.08); }
    sections.push(exhaust);

    // Sleek LED headlights & full-width taillight bar
    const head = mkSec(8);
    addBox(head.verts, head.norms, head.tris, hl * 0.99, -hw * 0.62, zBase + h * 0.28, 0.05, 0.19, 0.032);
    addBox(head.verts, head.norms, head.tris, hl * 0.99,  hw * 0.62, zBase + h * 0.28, 0.05, 0.19, 0.032);
    sections.push(head);

    const tail = mkSec(9);
    addBox(tail.verts, tail.norms, tail.tris, -hl * 1.00, 0, zBase + h * 0.44, 0.03, hw * 0.72, 0.032);
    sections.push(tail);

    const ind = mkSec(10);
    addBox(ind.verts, ind.norms, ind.tris, hl * 0.98, -hw * 0.80, zBase + h * 0.25, 0.03, 0.07, 0.022);
    addBox(ind.verts, ind.norms, ind.tris, hl * 0.98,  hw * 0.80, zBase + h * 0.25, 0.03, 0.07, 0.022);
    addBox(ind.verts, ind.norms, ind.tris, -hl * 1.00, -hw * 0.78, zBase + h * 0.40, 0.03, 0.07, 0.022);
    addBox(ind.verts, ind.norms, ind.tris, -hl * 1.00,  hw * 0.78, zBase + h * 0.40, 0.03, 0.07, 0.022);
    sections.push(ind);

    if (prof.neon) {
      const neon = mkSec(11);
      addBox(neon.verts, neon.norms, neon.tris, 0, -hw * 0.84, zBase + 0.02, car.wheelbase * 0.42, 0.025, 0.015);
      addBox(neon.verts, neon.norms, neon.tris, 0,  hw * 0.84, zBase + 0.02, car.wheelbase * 0.42, 0.025, 0.015);
      sections.push(neon);
    }

    const swMesh = mkSec(3);
    addCyl(swMesh.verts, swMesh.norms, swMesh.tris, 0, 0, 0, 0.175, 0.032, 20, 0);
    addBox(swMesh.verts, swMesh.norms, swMesh.tris, 0, 0, 0, 0.022, 0.16, 0.02);

    const wheels = [];
    const spokes = [5, 10, 6, 7, 12, 8][prof.rimStyle || 0];
    for (let w = 0; w < 4; w++) {
      const isLeft = w === 0 || w === 2;
      const tire = mkSec(12), rim = mkSec(13), brk = mkSec(14);
      addCyl(tire.verts, tire.norms, tire.tris, 0, 0, 0, car.tireR, 0.29, 28, 1);
      addCyl(rim.verts, rim.norms, rim.tris, 0, 0, 0, car.tireR * 0.66, 0.25, 24, 1);
      const side = isLeft ? -0.125 : 0.125;
      for (let i = 0; i < spokes; i++) {
        const a = (2 * Math.PI * i) / spokes;
        addBox(rim.verts, rim.norms, rim.tris, Math.cos(a) * car.tireR * 0.34, side, Math.sin(a) * car.tireR * 0.34, car.tireR * 0.23, 0.014, 0.018);
      }
      addCyl(brk.verts, brk.norms, brk.tris, 0, isLeft ? 0.04 : -0.04, 0, car.tireR * 0.48, 0.03, 18, 1);
      wheels.push([tire, rim, brk]);
    }

    return {
      meshVersion, wheelbase: car.wheelbase, frontWeightBias: car.frontBias,
      trackWidth: car.trackWidth, tireRadius: car.tireR,
      steeringWheelPivot: [0.32, -0.36, 0.74], exhaustTips: tips,
      chassisSections: sections, steeringWheelMesh: swMesh, wheels
    };
  }

  // ---- Persistent Sim State ----
  const profiles = {};
  CATALOG.forEach(c => {
    profiles[c.id] = {
      paint: [...c.paint], finish: c.finish, bodyKit: 1,
      spoiler: (c.class === 'Hypercar' || c.class === 'Racing Car') ? 2 : 1,
      rimStyle: 1, tire: c.class === 'Drift Car' ? 4 : 1, exhaust: 2, decal: 0,
      neon: false, neonColor: [0, 0.85, 1, 1], tint: 0.40, rideHeightMm: 0, camber: -1.2,
      engStage: 0, turboStage: 0, brakeStage: 0, transStage: 0, suspStage: 0,
      finalDrive: 1.0, brakeBias: 0.64, diffLock: c.class === 'Drift Car' ? 0.98 : 0.48
    };
  });

  const aiRivals = [
    { name: 'Racer_Valkyrie', car: 'Valkyrie X1', idx: 5, pos: [...CENTERLINE[5]], yawDeg: 0, speedMs: 28, spin: 0, lap: 1, color: [0.2, 0.7, 1.0, 1.0] },
    { name: 'Kuro_Drifter', car: 'Sakura S15', idx: 10, pos: [...CENTERLINE[10]], yawDeg: 0, speedMs: 24, spin: 0, lap: 1, color: [1.0, 0.3, 0.6, 1.0] },
    { name: 'LMP_Proto', car: 'LeMans LMP-R', idx: 15, pos: [...CENTERLINE[15]], yawDeg: 0, speedMs: 31, spin: 0, lap: 1, color: [0.95, 0.95, 0.98, 1.0] },
    { name: 'Detroit_V8', car: 'Ironclad V8', idx: 20, pos: [...CENTERLINE[20]], yawDeg: 0, speedMs: 22, spin: 0, lap: 1, color: [1.0, 0.65, 0.1, 1.0] },
    { name: 'Apex_Shadow', car: 'Kurogane RS', idx: 26, pos: [...CENTERLINE[26]], yawDeg: 0, speedMs: 23, spin: 0, lap: 1, color: [0.2, 0.95, 0.55, 1.0] }
  ];

  const sim = {
    screen: 'drive', // 'drive' | 'garage'
    raceMode: 'circuit', // 'circuit' | 'sprint' | 'drift' | 'timetrial' | 'freeroam'
    weather: 'Clear',
    timeOfDay: 15.5, // 0..24 hours (6.5=sunrise, 15.5=afternoon, 22.0=night)
    gpsTarget: null,
    credits: 350000,
    selectedId: 'supercar_apex_v10',
    compareId: 'hypercar_valkyrie_x1',
    meshVersion: 1,
    useMph: false,
    absOn: true,
    tcsOn: true,
    camMode: 0,
    camFov: 68,
    camPos: [-5.5, 0, 2.0],
    camRot: [0, 0, 0, 1],
    lookYaw: 0,
    lookPitch: 0,
    showroom: { orbitYaw: 35, orbitPitch: 14, zoom: 4.9, turntableYaw: 0, autoRotate: true, interior: false, interiorAlpha: 0 },
    input: { throttle: 0, brake: 0, steer: 0, handbrake: false, nitro: false },
    car: {
      pos: [...CENTERLINE[0]], yawDeg: 0, pitchDeg: 0, rollDeg: 0, vx: 0, vy: 0, yawRate: 0,
      speedMs: 0, rpm: 950, gear: 1, manualMode: false, turboBar: 0, nitro: 1.0, nitroActive: false,
      driftAngle: 0, drifting: false, driftScore: 0, steerSmoothed: 0, wheelSpin: [0, 0, 0, 0],
      headLow: false, headHigh: false, leftInd: false, rightInd: false, hazards: false, blinkTimer: 0, blinkOn: false,
      integrity: 1.0
    },
    race: { lap: 1, totalLaps: 3, nextCp: 1, lapTime: 0, bestTime: 0, totalTime: 0, driftTarget: 2500 }
  };

  function resetTrackCar(spawnPos) {
    const p0 = spawnPos || CENTERLINE[0];
    const p1 = CENTERLINE[1];
    const yaw = spawnPos ? 0 : Math.atan2(p1[1] - p0[1], p1[0] - p0[0]) * RAD;
    Object.assign(sim.car, {
      pos: [p0[0], p0[1], 0.04], yawDeg: yaw, pitchDeg: 0, rollDeg: 0, vx: 0, vy: 0, yawRate: 0,
      speedMs: 0, rpm: 950, gear: 1, turboBar: 0, nitro: 1.0, nitroActive: false,
      driftAngle: 0, drifting: false, driftScore: 0, steerSmoothed: 0, integrity: 1.0
    });
    sim.race = {
      lap: 1, totalLaps: sim.raceMode === 'sprint' ? 1 : 3, nextCp: 1,
      lapTime: 0, bestTime: 0, totalTime: 0, driftTarget: 2500
    };
    sim.camPos = [p0[0] - Math.cos(yaw * DEG) * 5.5, p0[1] - Math.sin(yaw * DEG) * 5.5, 2.0];
  }
  resetTrackCar();

  function getStats(id) {
    const c = CATALOG.find(x => x.id === id) || CATALOG[0];
    const p = profiles[c.id];
    const engMul = 1 + p.engStage * 0.10 + (p.turboStage > 0 ? 0.08 * p.turboStage : 0);
    const aeroTopPenalty = p.spoiler * 3 + p.bodyKit * 2;
    const hp = c.hp * engMul;
    const torque = c.torque * engMul;
    const topSpeed = (c.topSpeed + p.engStage * 12 + p.turboStage * 14 - aeroTopPenalty) / (p.finalDrive * 0.35 + 0.65);
    const zeroTo100 = clamp(c.zeroTo100 / Math.sqrt(engMul) / Math.sqrt(p.finalDrive), 1.7, 8.5);
    const handling = clamp(68 + (c.grip - 1.1) * 65 + p.spoiler * 3.5 + p.bodyKit * 2.5 + p.suspStage * 2.5 + (p.tire === 3 ? 8 : 0), 30, 99);
    const braking = clamp(65 + p.brakeStage * 7 + (c.grip - 1.1) * 35, 35, 99);
    const weight = c.weight - (p.bodyKit === 3 ? 45 : 0) - (p.exhaust >= 2 ? 12 : 0);
    const pi = Math.round(c.pi + p.engStage * 22 + p.turboStage * 20 + p.tire * 4 + p.suspStage * 10);
    return { hp, torque, weight, topSpeed, zeroTo100, handling, braking, pi };
  }

  function stepSim(dt) {
    const sr = sim.showroom;
    if (sr.autoRotate && !sr.interior) sr.turntableYaw = (sr.turntableYaw + 14 * dt) % 360;
    sr.interiorAlpha = clamp(sr.interiorAlpha + (sr.interior ? 1 : -1) * dt * 2.4, 0, 1);

    if (sim.screen !== 'drive') return;

    const c = CATALOG.find(x => x.id === sim.selectedId) || CATALOG[0];
    const p = profiles[c.id];
    const stats = getStats(c.id);
    const wInfo = WEATHER_PRESETS[sim.weather] || WEATHER_PRESETS.Clear;

    const thr = clamp(sim.input.throttle, 0, 1);
    const brk = clamp(sim.input.brake, 0, 1);
    const rawSteer = clamp(sim.input.steer, -1, 1);
    const hb = !!sim.input.handbrake;

    if (sim.car.leftInd || sim.car.rightInd || sim.car.hazards) {
      sim.car.blinkTimer += dt;
      if (sim.car.blinkTimer >= 0.42) { sim.car.blinkTimer = 0; sim.car.blinkOn = !sim.car.blinkOn; }
    } else sim.car.blinkOn = false;

    const yawRad = sim.car.yawDeg * DEG;
    const cosY = Math.cos(yawRad), sinY = Math.sin(yawRad);
    let vFwd = sim.car.vx * cosY + sim.car.vy * sinY;
    let vLat = -sim.car.vx * sinY + sim.car.vy * cosY;
    const speed = Math.hypot(vFwd, vLat);
    sim.car.speedMs = speed;

    const speedNorm = clamp(speed / 72, 0, 1);
    sim.car.steerSmoothed = lerp(sim.car.steerSmoothed, rawSteer * lerp(1.0, 0.48, speedNorm), clamp(dt * 9.5, 0, 1));

    const canNitro = sim.input.nitro && sim.car.nitro > 0.02 && thr > 0.1;
    sim.car.nitroActive = canNitro;
    if (canNitro) sim.car.nitro = Math.max(0, sim.car.nitro - 0.22 * dt);
    else sim.car.nitro = Math.min(1.0, sim.car.nitro + (sim.car.drifting ? 0.09 : 0.04) * dt);

    const maxSpeedMs = stats.topSpeed / 3.6;
    const accelForce = (stats.hp * 745.7) / Math.max(8, speed + 8) / c.weight;
    let ax = 0;
    if (thr > 0.05) {
      ax += clamp(accelForce * thr * (canNitro ? 1.38 : 1.0) * (sim.tcsOn ? 0.94 : 1.0) * (0.55 + 0.45 * wInfo.grip), 0, 18.0) * (1 - clamp(speed / maxSpeedMs, 0, 0.98));
    }
    if (brk > 0.05) ax -= brk * (vFwd > 0.8 ? (11.5 + p.brakeStage * 1.4) * wInfo.grip : 6.5);
    if (hb && speed > 0.5) ax -= 5.2;
    ax -= vFwd * (0.04 + 0.00055 * speed);
    vFwd = clamp(vFwd + ax * dt, -18, maxSpeedMs);

    const steerAngleRad = sim.car.steerSmoothed * c.maxSteerDeg * DEG;
    const targetYawRate = (speed > 0.5) ? (vFwd / c.wheelbase) * Math.tan(steerAngleRad) * (hb ? 1.35 : 0.92) : 0;
    const gripFactor = (p.tire === 4 ? 0.82 : 1.0) * (hb ? 0.32 : (sim.tcsOn ? 1.0 : 0.85)) * wInfo.grip;
    sim.car.yawRate = lerp(sim.car.yawRate, targetYawRate, clamp(dt * (hb ? 12 : 9), 0, 1));
    sim.car.yawDeg = normAngle(sim.car.yawDeg + sim.car.yawRate * RAD * dt);

    vLat += (-vFwd * sim.car.yawRate * (hb ? 0.52 : 0.24)) * dt;
    vLat *= Math.exp(-dt * (hb ? 1.7 : 5.0 * gripFactor));

    const nYaw = sim.car.yawDeg * DEG;
    sim.car.vx = vFwd * Math.cos(nYaw) - vLat * Math.sin(nYaw);
    sim.car.vy = vFwd * Math.sin(nYaw) + vLat * Math.cos(nYaw);
    sim.car.pos[0] += sim.car.vx * dt;
    sim.car.pos[1] += sim.car.vy * dt;
    sim.car.pos[2] = 0.04;

    sim.car.pitchDeg = lerp(sim.car.pitchDeg, clamp(-ax * 0.22, -4, 4), dt * 10);
    sim.car.rollDeg = lerp(sim.car.rollDeg, clamp(vFwd * sim.car.yawRate * 0.28, -5, 5), dt * 10);

    sim.car.driftAngle = speed > 3 ? Math.atan2(vLat, Math.abs(vFwd) + 0.5) * RAD : 0;
    sim.car.drifting = Math.abs(sim.car.driftAngle) > 10.5 && speed > 7.5;
    if (sim.car.drifting) sim.car.driftScore += Math.abs(sim.car.driftAngle) * speed * 0.12 * dt;

    if (!sim.car.manualMode) {
      if (vFwd < -0.6) sim.car.gear = -1;
      else {
        let g = 1;
        for (let i = 0; i < c.gears.length; i++) {
          const gTop = (c.redline * 0.92 * 2 * Math.PI / 60) * c.tireR / (c.gears[i] * c.finalDrive * p.finalDrive);
          if (vFwd > gTop && i + 1 < c.gears.length) g = i + 2;
        }
        sim.car.gear = g;
      }
    }
    const gRatio = sim.car.gear === -1 ? -3.4 : c.gears[clamp(sim.car.gear - 1, 0, c.gears.length - 1)];
    const coupledRpm = Math.abs((vFwd / c.tireR) * gRatio * c.finalDrive * p.finalDrive) * (60 / (2 * Math.PI));
    sim.car.rpm = lerp(sim.car.rpm, clamp(Math.max(coupledRpm, c.idle + thr * 2200), c.idle, c.redline), dt * 14);
    sim.car.turboBar = (c.hasTurbo || p.turboStage > 0)
      ? lerp(sim.car.turboBar, thr > 0.25 ? (c.maxBoost + p.turboStage * 0.35) * clamp((sim.car.rpm - 2000) / 3000, 0, 1) * thr : 0, dt * 3.5)
      : 0;

    for (let w = 0; w < 4; w++) sim.car.wheelSpin[w] = (sim.car.wheelSpin[w] + (vFwd / c.tireR) * dt) % (2 * Math.PI);

    // Circuit barriers only active in closed race modes (not Free Roam!)
    if (sim.raceMode !== 'freeroam') {
      let minD2 = 1e12, closest = 0;
      for (let i = 0; i < CENTERLINE.length; i++) {
        const dx = sim.car.pos[0] - CENTERLINE[i][0], dy = sim.car.pos[1] - CENTERLINE[i][1];
        const d2 = dx * dx + dy * dy;
        if (d2 < minD2) { minD2 = d2; closest = i; }
      }
      const dist = Math.sqrt(minD2);
      const maxR = TRACK_HW + 3.8;
      if (dist > maxR) {
        const nx = (CENTERLINE[closest][0] - sim.car.pos[0]) / dist;
        const ny = (CENTERLINE[closest][1] - sim.car.pos[1]) / dist;
        sim.car.pos[0] += nx * (dist - maxR);
        sim.car.pos[1] += ny * (dist - maxR);
        sim.car.vx *= 0.55; sim.car.vy *= 0.55;
        sim.car.integrity = Math.max(0.15, sim.car.integrity - 0.04);
      }
    }

    sim.race.lapTime += dt;
    sim.race.totalTime += dt;
    const cp = CHECKPOINTS[sim.race.nextCp];
    if (Math.hypot(sim.car.pos[0] - cp.pos[0], sim.car.pos[1] - cp.pos[1]) <= 16.0) {
      if (sim.race.nextCp === 0) {
        if (sim.race.bestTime === 0 || sim.race.lapTime < sim.race.bestTime) sim.race.bestTime = sim.race.lapTime;
        sim.race.lapTime = 0;
        sim.race.lap = Math.min(sim.race.totalLaps, sim.race.lap + 1);
      }
      sim.race.nextCp = (sim.race.nextCp + 1) % CHECKPOINTS.length;
    }

    // Update 5 AI / Multiplayer Rivals along circuit
    for (const ai of aiRivals) {
      const tgt = CENTERLINE[(ai.idx + 3) % CENTERLINE.length];
      const adx = tgt[0] - ai.pos[0], ady = tgt[1] - ai.pos[1];
      if (Math.hypot(adx, ady) < 15) {
        ai.idx = (ai.idx + 2) % CENTERLINE.length;
        if (ai.idx < 2) ai.lap = Math.min(3, ai.lap + 1);
      }
      const tyaw = Math.atan2(ady, adx) * RAD;
      ai.yawDeg = normAngle(ai.yawDeg + clamp(normAngle(tyaw - ai.yawDeg), -95 * dt, 95 * dt));
      const spd = ai.speedMs * (0.7 + 0.3 * wInfo.grip);
      ai.pos[0] += Math.cos(ai.yawDeg * DEG) * spd * dt;
      ai.pos[1] += Math.sin(ai.yawDeg * DEG) * spd * dt;
      ai.spin = (ai.spin + (spd / 0.35) * dt) % (2 * Math.PI);
    }

    // Camera
    const carQ = quatFromYawPitchRoll(sim.car.pitchDeg, sim.car.yawDeg, sim.car.rollDeg);
    if (sim.camMode === 0) {
      const distBack = 5.6 + speedNorm * 1.1 + (canNitro ? 0.5 : 0);
      const lookYawRad = (sim.car.yawDeg + sim.lookYaw) * DEG;
      const ideal = [sim.car.pos[0] - Math.cos(lookYawRad) * distBack, sim.car.pos[1] - Math.sin(lookYawRad) * distBack, 2.05];
      sim.camPos = sim.camPos.map((v, idx) => lerp(v, ideal[idx], clamp(dt * 12, 0, 1)));
      const dir = [sim.car.pos[0] - sim.camPos[0], sim.car.pos[1] - sim.camPos[1], 0.95 - sim.camPos[2]];
      sim.camRot = quatFromYawPitchRoll(Math.atan2(dir[2], Math.hypot(dir[0], dir[1])) * RAD, Math.atan2(dir[1], dir[0]) * RAD, 0);
      sim.camFov = lerp(sim.camFov, 66 + speedNorm * 16 + (canNitro ? 8 : 0), dt * 10);
    } else if (sim.camMode === 1) {
      const off = quatRotate(carQ, [-0.18, -0.36, 0.94]);
      sim.camPos = [sim.car.pos[0] + off[0], sim.car.pos[1] + off[1], sim.car.pos[2] + off[2]];
      sim.camRot = quatFromYawPitchRoll(sim.car.pitchDeg + sim.lookPitch, sim.car.yawDeg + sim.lookYaw, sim.car.rollDeg);
      sim.camFov = 76 + speedNorm * 8;
    } else if (sim.camMode === 2) {
      const off = quatRotate(carQ, [0.45, 0, 1.06]);
      sim.camPos = [sim.car.pos[0] + off[0], sim.car.pos[1] + off[1], sim.car.pos[2] + off[2]];
      sim.camRot = carQ;
      sim.camFov = 74 + speedNorm * 12;
    } else if (sim.camMode === 3) {
      const off = quatRotate(carQ, [2.15, 0, 0.44]);
      sim.camPos = [sim.car.pos[0] + off[0], sim.car.pos[1] + off[1], sim.car.pos[2] + off[2]];
      sim.camRot = carQ;
      sim.camFov = 84 + speedNorm * 14;
    } else {
      const t = performance.now() * 0.0005;
      sim.camPos = [sim.car.pos[0] + Math.cos(t) * 6.5, sim.car.pos[1] + Math.sin(t) * 6.5, 1.70];
      const dir = [sim.car.pos[0] - sim.camPos[0], sim.car.pos[1] - sim.camPos[1], 0.65 - sim.camPos[2]];
      sim.camRot = quatFromYawPitchRoll(Math.atan2(dir[2], Math.hypot(dir[0], dir[1])) * RAD, Math.atan2(dir[1], dir[0]) * RAD, 0);
      sim.camFov = 56;
    }
  }

  let lastTs = performance.now();
  function ensureTick() {
    const now = performance.now();
    const dt = clamp((now - lastTs) / 1000, 0.001, 0.05);
    lastTs = now;
    stepSim(dt);
  }

  function buildStatePayload() {
    ensureTick();
    const c = CATALOG.find(x => x.id === sim.selectedId) || CATALOG[0];
    const p = profiles[c.id];
    const stats = getStats(c.id);
    const cmpStats = getStats(sim.compareId);
    const sr = sim.showroom;
    const speedKmh = sim.car.speedMs * 3.6;
    const dispSpeed = Math.round(sim.useMph ? sim.car.speedMs * 2.23694 : speedKmh);
    const carQ = quatFromYawPitchRoll(sim.car.pitchDeg, sim.car.yawDeg, sim.car.rollDeg);
    const wInfo = WEATHER_PRESETS[sim.weather] || WEATHER_PRESETS.Clear;

    const oRad = sr.orbitYaw * DEG, pRad = sr.orbitPitch * DEG;
    const extPos = [-Math.cos(pRad) * Math.cos(oRad) * sr.zoom, -Math.cos(pRad) * Math.sin(oRad) * sr.zoom, 0.65 + Math.sin(pRad) * sr.zoom];
    const extYaw = Math.atan2(-extPos[1], -extPos[0]) * RAD;
    const extPitch = Math.atan2(0.65 - extPos[2], Math.hypot(extPos[0], extPos[1])) * RAD;
    const tQ = quatFromYawPitchRoll(0, sr.turntableYaw, 0);
    const intOff = quatRotate(tQ, [-0.26, -0.22, 0.96]);
    const a = smoothstep(sr.interiorAlpha);
    const sCamPos = extPos.map((v, i) => lerp(v, intOff[i], a));
    const sCamRot = quatFromYawPitchRoll(lerp(extPitch, -8, a), lerp(extYaw, sr.turntableYaw + 18, a), 0);

    const finishProps = [
      { met: 0.72, rough: 0.14 }, { met: 0.15, rough: 0.78 }, { met: 0.38, rough: 0.42 },
      { met: 0.78, rough: 0.15 }, { met: 0.96, rough: 0.06 }
    ][p.finish] || { met: 0.72, rough: 0.14 };

    const cp = CHECKPOINTS[sim.race.nextCp];
    const targetPt = sim.gpsTarget || cp.pos;
    const cpDist = Math.hypot(targetPt[0] - sim.car.pos[0], targetPt[1] - sim.car.pos[1]);
    const prog = clamp(((sim.race.lap - 1) * 10 + (sim.race.nextCp === 0 ? 10 : sim.race.nextCp - 1)) / (sim.race.totalLaps * 10), 0, 1);

    const aiList = aiRivals.map(ai => ({
      name: ai.name, car: ai.car, pos: ai.pos, rot: quatFromYawPitchRoll(0, ai.yawDeg, 0),
      speedKmh: ai.speedMs * 3.6, lap: ai.lap, color: ai.color,
      wheels: [0, 1, 2, 3].map(() => ({ steer: 0, spin: ai.spin, susp: 0 }))
    }));

    return {
      screen: sim.screen,
      raceMode: sim.raceMode,
      weather: sim.weather,
      weatherProps: wInfo,
      timeOfDay: sim.timeOfDay,
      gpsTarget: sim.gpsTarget,
      meshVersion: sim.meshVersion,
      vehicle: {
        id: c.id, name: c.name, pos: sim.car.pos, rot: carQ,
        speedKmh, rpm: sim.car.rpm, redline: c.redline, gear: sim.car.gear,
        turboBar: sim.car.turboBar, nitro: sim.car.nitro, nitroActive: sim.car.nitroActive,
        driftAngle: sim.car.driftAngle, drifting: sim.car.drifting, driftScore: Math.round(sim.car.driftScore),
        steerWheelDeg: sim.car.steerSmoothed * 270, integrity: sim.car.integrity,
        absOn: sim.absOn, tcsOn: sim.tcsOn,
        lighting: {
          headLow: sim.car.headLow || sim.timeOfDay >= 19 || sim.timeOfDay <= 6, headHigh: sim.car.headHigh,
          brake: sim.input.brake > 0.05 || sim.input.handbrake, reverse: sim.car.gear === -1,
          leftBlink: (sim.car.leftInd || sim.car.hazards) && sim.car.blinkOn,
          rightBlink: (sim.car.rightInd || sim.car.hazards) && sim.car.blinkOn
        },
        wheels: [0, 1, 2, 3].map(w => ({
          steer: w < 2 ? sim.car.steerSmoothed * c.maxSteerDeg : 0,
          spin: sim.car.wheelSpin[w], susp: 0, brakeGlow: sim.input.brake > 0.2 ? 0.7 : 0,
          smoke: (w >= 2 && (sim.car.drifting || sim.input.handbrake) && sim.car.speedMs > 5) ? 60 : 0,
          dust: 0, surface: 0, abs: sim.absOn && sim.input.brake > 0.4 && sim.car.speedMs > 4,
          tcs: sim.tcsOn && sim.input.throttle > 0.8 && sim.car.speedMs < 12
        }))
      },
      remote: aiList[0],
      opponents: aiList,
      camera: { mode: sim.camMode, fov: sim.camFov, pos: sim.camPos, rot: sim.camRot },
      hud: {
        speed: dispSpeed, unit: sim.useMph ? 'MPH' : 'KM/H',
        rpmNorm: clamp(sim.car.rpm / (c.redline + 300), 0, 1),
        shiftLight: sim.car.rpm >= c.redline * 0.92,
        gear: sim.car.gear === -1 ? 'R' : (sim.car.gear === 0 ? 'N' : String(sim.car.gear)),
        trans: sim.car.manualMode ? 'MANUAL' : 'AUTO',
        nitro: sim.car.nitro,
        posText: sim.raceMode === 'drift' ? `${Math.round(sim.car.driftScore)} PTS` : (sim.raceMode === 'freeroam' ? 'FREE ROAM' : '1st / 6'),
        lapText: sim.raceMode === 'drift' ? `TARGET ${sim.race.driftTarget}` : (sim.raceMode === 'freeroam' ? 'OPEN WORLD' : `LAP ${sim.race.lap} / ${sim.race.totalLaps}`),
        lapTime: fmtTime(sim.race.lapTime),
        bestTime: sim.race.bestTime > 0 ? fmtTime(sim.race.bestTime) : '--:--.---',
        totalTime: fmtTime(sim.race.totalTime),
        cpText: sim.gpsTarget ? 'GPS WAYPOINT' : `CP ${sim.race.nextCp + 1} / 10`,
        cpDist, cpBearing: 0,
        progress: prog, progressText: `${Math.round(prog * 100)}%`, nextCP: targetPt
      },
      audio: {
        engineHz: (sim.car.rpm / 60) * 1.4, engineGain: clamp(0.25 + (sim.car.rpm / c.redline) * 0.55, 0.2, 0.9),
        turboHz: lerp(1600, 4800, clamp(sim.car.turboBar / 1.6, 0, 1)), turboGain: clamp(sim.car.turboBar * 0.35, 0, 0.5),
        screechGain: (sim.car.drifting || (sim.input.handbrake && sim.car.speedMs > 5)) ? 0.55 : 0,
        screechPitch: 1.0, wind: clamp((speedKmh - 80) / 260, 0, 0.4), gravel: 0,
        nitro: sim.car.nitroActive ? 0.6 : 0, bov: 0, backfire: 0
      },
      effects: {
        nitroLen: sim.car.nitroActive ? 0.65 : 0, nitroInt: sim.car.nitroActive ? 0.95 : 0,
        backfire: 0, speedLines: clamp((speedKmh - 160) / 180 + (sim.car.nitroActive ? 0.35 : 0), 0, 1),
        skids: [], sparks: []
      },
      appearance: {
        paint: p.paint, metallic: finishProps.met, roughness: finishProps.rough,
        rimColor: [0.80, 0.82, 0.86, 1.0], neonOn: p.neon, neonColor: p.neonColor,
        tint: p.tint, caliper: p.brakeStage > 0 ? [0.9, 0.15, 0.12] : [0.45, 0.45, 0.48]
      },
      garage: {
        credits: sim.credits, selectedId: sim.selectedId, owned: !!c.owned,
        turntableYaw: sr.turntableYaw, autoRotate: sr.autoRotate, interior: sr.interior,
        camPos: sCamPos, camRot: sCamRot, camFov: lerp(50, 76, a),
        profile: p, stats,
        compare: {
          targetId: sim.compareId,
          hpDelta: stats.hp - cmpStats.hp, topSpeedDelta: stats.topSpeed - cmpStats.topSpeed,
          zeroTo100Delta: stats.zeroTo100 - cmpStats.zeroTo100, weightDelta: stats.weight - cmpStats.weight,
          handlingDelta: stats.handling - cmpStats.handling, brakingDelta: stats.braking - cmpStats.braking,
          piDelta: stats.pi - cmpStats.pi
        }
      }
    };
  }

  function handleAction(body) {
    const a = body.action;
    const c = CATALOG.find(x => x.id === sim.selectedId) || CATALOG[0];
    const p = profiles[c.id];
    if (a === 'switchScreen') { sim.screen = body.screen === 'garage' ? 'garage' : 'drive'; return { ok: true }; }
    if (a === 'setRaceMode') {
      sim.raceMode = body.mode || 'circuit';
      sim.screen = 'drive';
      const reg = WORLD_REGIONS.find(r =>
        (sim.raceMode === 'drift' && r.id === 'docks') ||
        (sim.raceMode === 'sprint' && r.id === 'downtown') ||
        (sim.raceMode === 'timetrial' && r.id === 'alpine') ||
        (sim.raceMode === 'freeroam' && r.id === 'coastal'));
      resetTrackCar(reg ? reg.pos : null);
      return { ok: true };
    }
    if (a === 'setWeather') { if (WEATHER_PRESETS[body.weather]) sim.weather = body.weather; return { ok: true }; }
    if (a === 'setTimeOfDay') { sim.timeOfDay = clamp(Number(body.hour || 15.5), 0, 24); return { ok: true }; }
    if (a === 'setGps') { sim.gpsTarget = body.pos || null; return { ok: true }; }
    if (a === 'fastTravel') {
      sim.screen = 'drive';
      if (body.mode) sim.raceMode = body.mode;
      resetTrackCar(body.pos || null);
      sim.gpsTarget = null;
      return { ok: true };
    }
    if (a === 'cycleCamera') { sim.camMode = (sim.camMode + 1) % 5; return { ok: true }; }
    if (a === 'toggleTrans') { sim.car.manualMode = !sim.car.manualMode; return { ok: true }; }
    if (a === 'shiftUp') { sim.car.gear = Math.min(c.gears.length, sim.car.gear + 1); return { ok: true }; }
    if (a === 'shiftDown') { sim.car.gear = Math.max(-1, sim.car.gear - 1); return { ok: true }; }
    if (a === 'toggleHeadlights') { sim.car.headLow = !sim.car.headLow; return { ok: true }; }
    if (a === 'toggleHighBeam') { sim.car.headLow = true; sim.car.headHigh = !sim.car.headHigh; return { ok: true }; }
    if (a === 'leftInd') { sim.car.leftInd = !sim.car.leftInd; sim.car.rightInd = false; sim.car.hazards = false; return { ok: true }; }
    if (a === 'rightInd') { sim.car.rightInd = !sim.car.rightInd; sim.car.leftInd = false; sim.car.hazards = false; return { ok: true }; }
    if (a === 'hazards') { sim.car.hazards = !sim.car.hazards; return { ok: true }; }
    if (a === 'toggleABS') { sim.absOn = !sim.absOn; return { ok: true }; }
    if (a === 'toggleTCS') { sim.tcsOn = !sim.tcsOn; return { ok: true }; }
    if (a === 'toggleMph') { sim.useMph = !sim.useMph; return { ok: true }; }
    if (a === 'repair') { sim.car.integrity = 1.0; return { ok: true }; }
    if (a === 'resetTrack') { resetTrackCar(); return { ok: true }; }
    if (a === 'spawnToTrack') {
      if (!c.owned) return { ok: false, msg: 'Purchase vehicle before driving' };
      resetTrackCar(); sim.screen = 'drive'; sim.meshVersion++; return { ok: true };
    }
    if (a === 'garageSelect') { sim.selectedId = body.vehicleId; sim.meshVersion++; return { ok: true }; }
    if (a === 'garageCompare') { sim.compareId = body.vehicleId; return { ok: true }; }
    if (a === 'garageAddCredits') { sim.credits += 100000; return { ok: true }; }
    if (a === 'garageBuy') {
      if (c.owned) return { ok: false, msg: 'Already owned' };
      if (sim.credits < c.price) return { ok: false, msg: 'Insufficient credits' };
      sim.credits -= c.price; c.owned = true; sim.meshVersion++; return { ok: true };
    }
    if (a === 'garageOrbit') { sim.showroom.orbitYaw = (sim.showroom.orbitYaw + (body.dy || 0)) % 360; sim.showroom.orbitPitch = clamp(sim.showroom.orbitPitch + (body.dp || 0), 3, 65); return { ok: true }; }
    if (a === 'garageZoom') { sim.showroom.zoom = clamp(sim.showroom.zoom + (body.dz || 0), 2.8, 8.5); return { ok: true }; }
    if (a === 'garageTurntable') { sim.showroom.autoRotate = !!body.auto; return { ok: true }; }
    if (a === 'garageInterior') { sim.showroom.interior = !!body.enter; return { ok: true }; }
    if (a === 'garagePaint') { p.paint = [body.r, body.g, body.b, 1.0]; p.finish = Math.round(body.finish || 0); return { ok: true }; }
    if (a === 'garageNeon') { p.neon = !!body.enabled; p.neonColor = [body.r, body.g, body.b, 1.0]; sim.meshVersion++; return { ok: true }; }
    if (a === 'garageTint') { p.tint = clamp(body.tint || 0, 0, 0.95); return { ok: true }; }
    if (a === 'garagePart') {
      if (!c.owned) return { ok: false, msg: 'Buy vehicle first' };
      const v = Math.round(body.val || 0);
      if (body.kind === 'bodyKit') p.bodyKit = v;
      else if (body.kind === 'spoiler') p.spoiler = v;
      else if (body.kind === 'rim') p.rimStyle = v;
      else if (body.kind === 'tire') p.tire = v;
      else if (body.kind === 'exhaust') p.exhaust = v;
      else if (body.kind === 'engine') p.engStage = v;
      else if (body.kind === 'turbo') p.turboStage = v;
      else if (body.kind === 'brake') p.brakeStage = v;
      else if (body.kind === 'trans') p.transStage = v;
      else if (body.kind === 'susp') p.suspStage = v;
      sim.meshVersion++;
      return { ok: true };
    }
    if (a === 'garageTune') {
      p.rideHeightMm = body.rideHeightMm || 0; p.camber = body.camber || -1.2;
      p.finalDrive = body.finalDrive || 1.0; p.brakeBias = body.brakeBias || 0.64; p.diffLock = body.diffLock || 0.5;
      sim.meshVersion++;
      return { ok: true };
    }
    return { ok: true };
  }

  window.ApexStandaloneSim = {
    handle(path, opts) {
      const body = opts && opts.body ? JSON.parse(opts.body) : {};
      if (path === '/api/world') {
        return {
          trackHalfWidth: TRACK_HW, centerline: CENTERLINE, worldRoads: WORLD_ROADS,
          regions: WORLD_REGIONS, checkpoints: CHECKPOINTS,
          catalog: CATALOG.map(c => ({ ...c, ...getStats(c.id) }))
        };
      }
      if (path.startsWith('/api/mesh')) {
        const car = CATALOG.find(x => x.id === sim.selectedId) || CATALOG[0];
        const target = path.includes('remote') ? 'remote' : 'player';
        const chosen = target === 'remote' ? CATALOG[1] : car;
        return buildVehicleMeshPayload(chosen, profiles[chosen.id], sim.meshVersion);
      }
      if (path === '/api/state') return buildStatePayload();
      if (path === '/api/input') {
        sim.input = { ...sim.input, ...body };
        if (typeof body.lookYaw === 'number') sim.lookYaw = body.lookYaw;
        if (typeof body.lookPitch === 'number') sim.lookPitch = body.lookPitch;
        return { ok: true };
      }
      if (path === '/api/action') return handleAction(body);
      return { ok: false };
    }
  };
})();
