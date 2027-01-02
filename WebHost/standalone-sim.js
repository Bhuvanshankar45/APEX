(() => {
  'use strict';

  const DEG = Math.PI / 180;
  const RAD = 180 / Math.PI;
  const clamp = (v, lo, hi) => Math.max(lo, Math.min(hi, v));
  const lerp = (a, b, t) => a + (b - a) * t;
  const moveTowards = (cur, tgt, maxD) => Math.abs(tgt - cur) <= maxD ? tgt : cur + (tgt > cur ? maxD : -maxD);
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

  const RAW_CATALOG = [
    {
      id: 'bugatti_chiron_ss', name: 'Bugatti Chiron Super Sport 300+', manufacturer: 'Bugatti', class: 'Hypercar', silhouette: 'hyper_w16',
      price: 3900000, owned: false, hp: 1600, torque: 1600, weight: 1978, topSpeed: 490, zeroTo100: 2.1,
      length: 4.54, width: 2.04, height: 1.21, wheelbase: 2.71, trackWidth: 1.72, frontBias: 0.44, tireR: 0.35,
      redline: 7100, idle: 900, gears: [3.20, 2.22, 1.66, 1.30, 1.04, 0.85, 0.70], finalDrive: 3.40,
      hasTurbo: true, maxBoost: 1.90, maxSteerDeg: 29, grip: 1.46, driftRet: 0.72, noseSlope: 0.48, cabinScale: 0.96,
      paint: [0.06, 0.08, 0.12, 1.0], finish: 4
    },
    {
      id: 'koenigsegg_jesko', name: 'Koenigsegg Jesko Absolut', manufacturer: 'Koenigsegg', class: 'Hypercar', silhouette: 'hyper_w16',
      price: 3400000, owned: false, hp: 1600, torque: 1500, weight: 1390, topSpeed: 482, zeroTo100: 2.15,
      length: 4.71, width: 2.03, height: 1.21, wheelbase: 2.70, trackWidth: 1.73, frontBias: 0.44, tireR: 0.35,
      redline: 8500, idle: 1000, gears: [3.15, 2.25, 1.72, 1.38, 1.12, 0.92, 0.76, 0.63], finalDrive: 3.35,
      hasTurbo: true, maxBoost: 1.85, maxSteerDeg: 30, grip: 1.48, driftRet: 0.74, noseSlope: 0.54, cabinScale: 0.94,
      paint: [0.85, 0.88, 0.92, 1.0], finish: 0
    },
    {
      id: 'pagani_huayra_r', name: 'Pagani Huayra R', manufacturer: 'Pagani', class: 'Hypercar', silhouette: 'pagani_twin',
      price: 3100000, owned: false, hp: 850, torque: 750, weight: 1050, topSpeed: 370, zeroTo100: 2.4,
      length: 4.78, width: 2.05, height: 1.16, wheelbase: 2.80, trackWidth: 1.72, frontBias: 0.44, tireR: 0.34,
      redline: 9000, idle: 1150, gears: [3.18, 2.28, 1.70, 1.34, 1.08, 0.88], finalDrive: 3.65,
      hasTurbo: false, maxBoost: 0, maxSteerDeg: 31, grip: 1.56, driftRet: 0.70, noseSlope: 0.52, cabinScale: 0.90,
      paint: [0.10, 0.14, 0.24, 1.0], finish: 4
    },
    {
      id: 'lambo_revuelto', name: 'Lamborghini Revuelto V12', manufacturer: 'Lamborghini', class: 'Hypercar', silhouette: 'lambo_wedge',
      price: 608000, owned: false, hp: 1001, torque: 1062, weight: 1772, topSpeed: 355, zeroTo100: 2.5,
      length: 4.95, width: 2.03, height: 1.16, wheelbase: 2.78, trackWidth: 1.72, frontBias: 0.44, tireR: 0.35,
      redline: 9500, idle: 1050, gears: [3.30, 2.30, 1.70, 1.32, 1.04, 0.85, 0.71, 0.60], finalDrive: 3.65,
      hasTurbo: false, maxBoost: 0, maxSteerDeg: 31, grip: 1.44, driftRet: 0.74, noseSlope: 0.58, cabinScale: 0.92,
      paint: [0.96, 0.36, 0.04, 1.0], finish: 3
    },
    {
      id: 'ferrari_sf90_xx', name: 'Ferrari SF90 XX Stradale', manufacturer: 'Ferrari', class: 'Supercar', silhouette: 'lambo_wedge',
      price: 850000, owned: false, hp: 1016, torque: 804, weight: 1560, topSpeed: 340, zeroTo100: 2.3,
      length: 4.85, width: 2.01, height: 1.22, wheelbase: 2.65, trackWidth: 1.68, frontBias: 0.45, tireR: 0.34,
      redline: 8300, idle: 950, gears: [3.32, 2.28, 1.68, 1.30, 1.04, 0.86, 0.72, 0.62], finalDrive: 3.70,
      hasTurbo: true, maxBoost: 1.35, maxSteerDeg: 31, grip: 1.45, driftRet: 0.73, noseSlope: 0.50, cabinScale: 0.95,
      paint: [0.86, 0.06, 0.08, 1.0], finish: 0
    },
    {
      id: 'lambo_huracan_sto', name: 'Lamborghini Huracán STO', manufacturer: 'Lamborghini', class: 'Supercar', silhouette: 'lambo_wedge',
      price: 340000, owned: true, hp: 631, torque: 565, weight: 1339, topSpeed: 325, zeroTo100: 2.9,
      length: 4.55, width: 1.94, height: 1.22, wheelbase: 2.62, trackWidth: 1.67, frontBias: 0.43, tireR: 0.34,
      redline: 8500, idle: 950, gears: [3.35, 2.28, 1.66, 1.28, 1.03, 0.85, 0.72], finalDrive: 3.85,
      hasTurbo: false, maxBoost: 0, maxSteerDeg: 32, grip: 1.42, driftRet: 0.73, noseSlope: 0.56, cabinScale: 0.95,
      paint: [0.06, 0.54, 0.88, 1.0], finish: 0
    },
    {
      id: 'mclaren_765lt', name: 'McLaren 765LT', manufacturer: 'McLaren', class: 'Supercar', silhouette: 'pagani_twin',
      price: 382000, owned: false, hp: 755, torque: 800, weight: 1339, topSpeed: 330, zeroTo100: 2.7,
      length: 4.60, width: 1.93, height: 1.16, wheelbase: 2.67, trackWidth: 1.66, frontBias: 0.43, tireR: 0.34,
      redline: 8200, idle: 920, gears: [3.28, 2.26, 1.64, 1.26, 1.00, 0.83, 0.70], finalDrive: 3.75,
      hasTurbo: true, maxBoost: 1.45, maxSteerDeg: 32, grip: 1.41, driftRet: 0.72, noseSlope: 0.50, cabinScale: 0.94,
      paint: [0.95, 0.45, 0.05, 1.0], finish: 3
    },
    {
      id: 'porsche_911_gt3rs', name: 'Porsche 911 GT3 RS (992)', manufacturer: 'Porsche', class: 'Racing Car', silhouette: 'gt_rear',
      price: 245000, owned: false, hp: 518, torque: 465, weight: 1450, topSpeed: 296, zeroTo100: 3.0,
      length: 4.57, width: 1.90, height: 1.32, wheelbase: 2.46, trackWidth: 1.62, frontBias: 0.39, tireR: 0.345,
      redline: 9000, idle: 950, gears: [3.42, 2.34, 1.72, 1.34, 1.08, 0.89, 0.75], finalDrive: 3.95,
      hasTurbo: false, maxBoost: 0, maxSteerDeg: 33, grip: 1.54, driftRet: 0.71, noseSlope: 0.40, cabinScale: 1.00,
      paint: [0.92, 0.94, 0.96, 1.0], finish: 0
    },
    {
      id: 'chevy_corvette_z06', name: 'Chevrolet Corvette C8 Z06', manufacturer: 'Chevrolet', class: 'Supercar', silhouette: 'lambo_wedge',
      price: 115000, owned: true, hp: 670, torque: 623, weight: 1560, topSpeed: 314, zeroTo100: 2.6,
      length: 4.69, width: 2.02, height: 1.23, wheelbase: 2.72, trackWidth: 1.68, frontBias: 0.42, tireR: 0.345,
      redline: 8600, idle: 900, gears: [3.38, 2.26, 1.64, 1.26, 1.00, 0.82, 0.69, 0.59], finalDrive: 3.80,
      hasTurbo: false, maxBoost: 0, maxSteerDeg: 32, grip: 1.36, driftRet: 0.74, noseSlope: 0.44, cabinScale: 0.96,
      paint: [0.94, 0.76, 0.08, 1.0], finish: 0
    },
    {
      id: 'nissan_gtr_nismo', name: 'Nissan GT-R Nismo (R35)', manufacturer: 'Nissan', class: 'Sports Car', silhouette: 'jdm_coupe',
      price: 220000, owned: true, hp: 600, torque: 652, weight: 1720, topSpeed: 315, zeroTo100: 2.7,
      length: 4.69, width: 1.90, height: 1.37, wheelbase: 2.78, trackWidth: 1.60, frontBias: 0.54, tireR: 0.345,
      redline: 7100, idle: 850, gears: [3.48, 2.30, 1.65, 1.25, 0.98, 0.78], finalDrive: 3.70,
      hasTurbo: true, maxBoost: 1.38, maxSteerDeg: 33, grip: 1.34, driftRet: 0.73, noseSlope: 0.32, cabinScale: 1.04,
      paint: [0.78, 0.80, 0.84, 1.0], finish: 2
    },
    {
      id: 'chevy_camaro_zl1', name: 'Chevrolet Camaro ZL1 1LE', manufacturer: 'Chevrolet', class: 'Muscle Car', silhouette: 'muscle',
      price: 88000, owned: true, hp: 650, torque: 881, weight: 1735, topSpeed: 318, zeroTo100: 3.4,
      length: 4.78, width: 1.90, height: 1.34, wheelbase: 2.81, trackWidth: 1.63, frontBias: 0.54, tireR: 0.345,
      redline: 6500, idle: 750, gears: [3.65, 2.34, 1.62, 1.20, 0.96, 0.76], finalDrive: 3.55,
      hasTurbo: true, maxBoost: 0.95, maxSteerDeg: 33, grip: 1.26, driftRet: 0.72, noseSlope: 0.25, cabinScale: 1.08,
      paint: [0.12, 0.14, 0.18, 1.0], finish: 1
    },
    {
      id: 'nissan_silvia_s15', name: 'Nissan Silvia S15 Spec-R Drift', manufacturer: 'Nissan', class: 'Drift Car', silhouette: 'jdm_coupe',
      price: 68000, owned: true, hp: 560, torque: 540, weight: 1235, topSpeed: 288, zeroTo100: 3.6,
      length: 4.44, width: 1.88, height: 1.26, wheelbase: 2.53, trackWidth: 1.62, frontBias: 0.53, tireR: 0.32,
      redline: 8000, idle: 1050, gears: [3.40, 2.25, 1.58, 1.22, 1.00, 0.84], finalDrive: 4.30,
      hasTurbo: true, maxBoost: 1.55, maxSteerDeg: 46, grip: 1.18, driftRet: 0.84, noseSlope: 0.34, cabinScale: 1.02,
      paint: [0.92, 0.20, 0.55, 1.0], finish: 0
    },
    {
      id: 'mercedes_s63_amg', name: 'Mercedes-AMG S 63 E Performance', manufacturer: 'Mercedes', class: 'Luxury Sedan', silhouette: 'luxury_sedan',
      price: 185000, owned: true, hp: 791, torque: 1430, weight: 2520, topSpeed: 295, zeroTo100: 3.2,
      length: 5.34, width: 1.95, height: 1.50, wheelbase: 3.21, trackWidth: 1.66, frontBias: 0.52, tireR: 0.36,
      redline: 6800, idle: 700, gears: [3.60, 2.38, 1.72, 1.30, 1.00, 0.82, 0.68], finalDrive: 3.25,
      hasTurbo: true, maxBoost: 1.30, maxSteerDeg: 32, grip: 1.30, driftRet: 0.68, noseSlope: 0.24, cabinScale: 1.06,
      paint: [0.09, 0.11, 0.15, 1.0], finish: 0
    },
    {
      id: 'rolls_ghost_black', name: 'Rolls-Royce Ghost Black Badge', manufacturer: 'Rolls-Royce', class: 'Luxury Sedan', silhouette: 'luxury_sedan',
      price: 420000, owned: false, hp: 591, torque: 900, weight: 2490, topSpeed: 265, zeroTo100: 4.5,
      length: 5.54, width: 2.00, height: 1.57, wheelbase: 3.29, trackWidth: 1.69, frontBias: 0.51, tireR: 0.37,
      redline: 6200, idle: 650, gears: [3.70, 2.40, 1.70, 1.28, 0.98, 0.78, 0.64], finalDrive: 3.15,
      hasTurbo: true, maxBoost: 1.05, maxSteerDeg: 31, grip: 1.24, driftRet: 0.65, noseSlope: 0.20, cabinScale: 1.08,
      paint: [0.05, 0.05, 0.07, 1.0], finish: 2
    },
    {
      id: 'lamborghini_urus', name: 'Lamborghini Urus Performante', manufacturer: 'Lamborghini', class: 'SUV', silhouette: 'suv_box',
      price: 265000, owned: false, hp: 657, torque: 850, weight: 2150, topSpeed: 306, zeroTo100: 3.3,
      length: 5.13, width: 2.02, height: 1.62, wheelbase: 3.00, trackWidth: 1.71, frontBias: 0.52, tireR: 0.40,
      redline: 6800, idle: 800, gears: [3.65, 2.38, 1.74, 1.32, 1.02, 0.82, 0.68], finalDrive: 3.45,
      hasTurbo: true, maxBoost: 1.45, maxSteerDeg: 33, grip: 1.34, offRoadMult: 1.32, driftRet: 0.70, noseSlope: 0.32, cabinScale: 1.12,
      paint: [0.95, 0.72, 0.06, 1.0], finish: 0
    },
    {
      id: 'mercedes_g63_amg', name: 'Mercedes-AMG G 63 4x4 Squared', manufacturer: 'Mercedes', class: 'Off-Road', silhouette: 'offroad_rig',
      price: 245000, owned: true, hp: 577, torque: 850, weight: 2560, topSpeed: 235, zeroTo100: 4.3,
      length: 4.87, width: 2.04, height: 1.98, wheelbase: 2.89, trackWidth: 1.76, frontBias: 0.51, tireR: 0.44,
      redline: 6600, idle: 750, gears: [3.85, 2.50, 1.82, 1.36, 1.05, 0.84], finalDrive: 3.75,
      hasTurbo: true, maxBoost: 1.25, maxSteerDeg: 34, grip: 1.22, offRoadMult: 1.48, driftRet: 0.68, noseSlope: 0.16, cabinScale: 1.14,
      paint: [0.12, 0.24, 0.16, 1.0], finish: 1
    },
    {
      id: 'ford_raptor_r', name: 'Ford F-150 Raptor R V8', manufacturer: 'Ford', class: 'Pickup Truck', silhouette: 'pickup_truck',
      price: 112000, owned: false, hp: 700, torque: 868, weight: 2690, topSpeed: 215, zeroTo100: 3.9,
      length: 5.91, width: 2.19, height: 2.02, wheelbase: 3.69, trackWidth: 1.86, frontBias: 0.56, tireR: 0.46,
      redline: 6700, idle: 780, gears: [3.95, 2.55, 1.85, 1.38, 1.06, 0.85], finalDrive: 3.85,
      hasTurbo: true, maxBoost: 1.10, maxSteerDeg: 33, grip: 1.18, offRoadMult: 1.46, driftRet: 0.72, noseSlope: 0.18, cabinScale: 1.12,
      paint: [0.88, 0.22, 0.08, 1.0], finish: 0
    },
    {
      id: 'ram_trx_baja', name: 'RAM 1500 TRX Baja Trophy', manufacturer: 'RAM', class: 'Pickup Truck', silhouette: 'pickup_truck',
      price: 108000, owned: false, hp: 702, torque: 881, weight: 2880, topSpeed: 222, zeroTo100: 4.1,
      length: 5.88, width: 2.22, height: 2.04, wheelbase: 3.68, trackWidth: 1.88, frontBias: 0.56, tireR: 0.46,
      redline: 6400, idle: 760, gears: [3.90, 2.52, 1.82, 1.36, 1.04, 0.84], finalDrive: 3.78,
      hasTurbo: true, maxBoost: 1.05, maxSteerDeg: 33, grip: 1.17, offRoadMult: 1.50, driftRet: 0.72, noseSlope: 0.18, cabinScale: 1.12,
      paint: [0.68, 0.54, 0.34, 1.0], finish: 1
    }
  ];

  function computeBaseSpecScore(c) {
    const pwrToWt = c.hp / (c.weight / 1000);
    return Math.round(pwrToWt * 0.44 + c.topSpeed * 0.78 + (10 - c.zeroTo100) * 32 + c.grip * 115);
  }
  function buildRankedCatalog(list) {
    return list
      .map(c => ({ ...c, pi: c.pi || computeBaseSpecScore(c), hpPerTon: c.hpPerTon || Math.round(c.hp / (c.weight / 1000)) }))
      .sort((a, b) => b.pi - a.pi)
      .map((c, idx) => ({
        ...c,
        rank: idx + 1,
        tier: c.pi >= 920 ? 'S+' : (c.pi >= 740 ? 'S' : (c.pi >= 600 ? 'A' : (c.pi >= 460 ? 'B' : 'C')))
      }));
  }
  let CATALOG = buildRankedCatalog(RAW_CATALOG);

  // ---- Inter-City Brazil Open-World Network (São Paulo <-> Rio <-> Campinas <-> Santos <-> BH <-> Curitiba <-> Brasília) ----
  const CITY_LIMIT = 2450;
  const WORLD_CITIES = [
    { id: 'sp', name: 'São Paulo — Downtown 5x5 Core', center: [0, 0], gridR: 320, isMainGrid: true, desc: 'Full 5x5 Downtown skyscrapers, Luxury Jardins, Residential & Garages' },
    { id: 'rio', name: 'Rio — Copacabana & Harbor', center: [1750, 350], gridR: 180, desc: 'Atlantic beachfront, Cristo Redentor, Sugarloaf & Mafia compound' },
    { id: 'santos', name: 'Santos — Industrial Port Docks', center: [550, -1300], gridR: 160, desc: 'Industrial warehouses, shipping docks & stunt harbor ramps' },
    { id: 'campinas', name: 'Campinas — Residential & Tech', center: [-1500, 850], gridR: 160, desc: 'Suburban neighborhoods, chop-shop & off-road trails' },
    { id: 'curitiba', name: 'Curitiba — Serra & Tracks', center: [-1650, -1100], gridR: 160, desc: 'Southern expressways, mountain dirt loops & racing hairpins' },
    { id: 'bh', name: 'Belo Horizonte — Luxury Hills', center: [450, 1800], gridR: 150, desc: 'Hilltop luxury villas, mines & northern cartel route' },
    { id: 'brasilia', name: 'Brasília — Eixo Monumental', center: [-550, 2000], gridR: 160, desc: 'Grand 6-lane avenue, government plazas & National Congress' }
  ];

  const CITY_STREETS = [];
  for (const hub of WORLD_CITIES) {
    const [cx, cy] = hub.center;
    const r = hub.gridR;
    const offs = hub.isMainGrid ? [-320, -160, 0, 160, 320] : [-r, 0, r];
    for (const off of offs) {
      CITY_STREETS.push({ axis: 'x', coord: cy + off, min: cx - r - 35, max: cx + r + 35, halfWidth: off === 0 ? 11.5 : 8.5 });
      CITY_STREETS.push({ axis: 'y', coord: cx + off, min: cy - r - 35, max: cy + r + 35, halfWidth: off === 0 ? 11.5 : 8.5 });
    }
  }
  // Guarulhos International Airport Runway & Taxiways
  CITY_STREETS.push({ axis: 'x', coord: -680, min: -460, max: 680, halfWidth: 18.0, isRunway: true });
  CITY_STREETS.push({ axis: 'x', coord: -745, min: -460, max: 680, halfWidth: 9.0 });
  CITY_STREETS.push({ axis: 'y', coord: 0, min: -760, max: -320, halfWidth: 10.5 });

  const HIGHWAY_SEGMENTS = [
    { name: 'Via Dutra (SP ↔ Rio)', halfWidth: 13.5, pts: [[320, 0], [680, 120], [1080, 240], [1420, 310], [1570, 350]] },
    { name: 'Via Anchieta (SP ↔ Santos)', halfWidth: 12.5, pts: [[0, -320], [180, -640], [380, -960], [550, -1140]] },
    { name: 'Rio-Santos Coastal Hwy', halfWidth: 12.0, pts: [[710, -1300], [1220, -820], [1620, -260], [1750, 170]] },
    { name: 'Bandeirantes (SP ↔ Campinas)', halfWidth: 12.5, pts: [[-320, 0], [-720, 340], [-1120, 620], [-1340, 850]] },
    { name: 'Régis Bittencourt (SP ↔ Curitiba)', halfWidth: 12.5, pts: [[-320, -160], [-780, -480], [-1220, -820], [-1490, -1100]] },
    { name: 'BR-040 (Rio ↔ Belo Horizonte)', halfWidth: 12.0, pts: [[1750, 530], [1360, 1080], [920, 1520], [600, 1800]] },
    { name: 'BR-381 (SP ↔ Belo Horizonte)', halfWidth: 12.0, pts: [[0, 320], [150, 780], [310, 1320], [450, 1650]] },
    { name: 'BR-040 Norte (BH ↔ Brasília)', halfWidth: 12.5, pts: [[300, 1800], [-40, 1910], [-390, 2000]] },
    { name: 'BR-050 (Campinas ↔ Brasília)', halfWidth: 12.0, pts: [[-1500, 1010], [-1240, 1480], [-920, 1820], [-710, 2000]] }
  ];

  // Bridges, Highway Mountain Tunnels, Stunt Ramps, Car Dealerships, Ownable Garages & Parking Lots
  const TUNNELS = [
    { id: 'tun_dutra', name: 'Túnel Serra das Araras', pos: [1080, 240, 0], yawDeg: 14, len: 110, halfW: 15, height: 10 },
    { id: 'tun_anchieta', name: 'Túnel Imigrantes Serra', pos: [280, -800, 0], yawDeg: -60, len: 105, halfW: 14, height: 10 },
    { id: 'tun_fernand', name: 'Túnel Mantiqueira BR-381', pos: [230, 1050, 0], yawDeg: 73, len: 100, halfW: 14, height: 10 }
  ];
  const BRIDGES = [
    { id: 'br_pinheiros', name: 'Ponte Octávio Frias (Downtown)', pos: [410, 0, 0], yawDeg: 14, len: 120, halfW: 15 },
    { id: 'br_santos', name: 'Ponte Porto de Santos', pos: [1220, -820, 0], yawDeg: 45, len: 130, halfW: 14 },
    { id: 'br_guanabara', name: 'Ponte Rio–Niterói Approach', pos: [1750, 10, 0], yawDeg: 80, len: 110, halfW: 14 }
  ];
  const STUNT_RAMPS = [
    { id: 'ramp_gru', name: 'GRU Runway Launch Ramp', pos: [180, -680, 0], yawDeg: 0, len: 18, halfW: 5.5, height: 3.4 },
    { id: 'ramp_santos', name: 'Santos Dock Container Jump', pos: [620, -1300, 0], yawDeg: 0, len: 16, halfW: 5.0, height: 3.2 },
    { id: 'ramp_paulista', name: 'Paulista Overpass Kick', pos: [120, 160, 0], yawDeg: 0, len: 15, halfW: 4.8, height: 2.8 },
    { id: 'ramp_copa', name: 'Copacabana Pier Jump', pos: [1860, 350, 0], yawDeg: 0, len: 16, halfW: 5.2, height: 3.2 },
    { id: 'ramp_campinas', name: 'Campinas Quarry Canyon Leap', pos: [-1500, 740, 0], yawDeg: 90, len: 18, halfW: 5.5, height: 3.6 },
    { id: 'ramp_curitiba', name: 'Curitiba Hairpin Table', pos: [-1650, -990, 0], yawDeg: 90, len: 16, halfW: 5.0, height: 3.0 }
  ];
  const DEALERSHIPS = [
    { id: 'deal_sp', name: 'Apex Exotics Paulista Showroom', pos: [80, 80, 0], district: 'Downtown' },
    { id: 'deal_rio', name: 'Copacabana Luxury Motors', pos: [1700, 270, 0], district: 'Luxury' },
    { id: 'deal_camp', name: 'Campinas 4x4 & Pickup Outfitter', pos: [-1420, 820, 0], district: 'Industrial' }
  ];
  const GARAGES = [
    { id: 'gar_sp', name: 'Paulista Penthouse Garage', pos: [-80, 80, 0], price: 0, owned: true },
    { id: 'gar_rio', name: 'Copacabana Ocean Villa Garage', pos: [1780, 420, 0], price: 180000, owned: false },
    { id: 'gar_santos', name: 'Santos Harbor Drift Warehouse', pos: [480, -1220, 0], price: 120000, owned: false },
    { id: 'gar_brasilia', name: 'Brasília Sovereign Underground', pos: [-490, 1940, 0], price: 240000, owned: false }
  ];
  const PARKING_LOTS = [
    { id: 'park_sp_mall', name: 'Paulista Underground Plaza Lot', pos: [-80, -80, 0], slots: 6 },
    { id: 'park_gru', name: 'GRU Terminal VIP Parking', pos: [-260, -755, 0], slots: 8 },
    { id: 'park_rio', name: 'Copacabana Promenade Lot', pos: [1860, 240, 0], slots: 6 },
    { id: 'park_santos', name: 'Santos Terminal Bay 4', pos: [620, -1220, 0], slots: 6 },
    { id: 'park_curitiba', name: 'Curitiba Civic Park Lot', pos: [-1580, -1040, 0], slots: 6 }
  ];
  const SERVICE_CENTRES = [
    { id: 'svc_sp', name: 'Paulista Auto Service & Repair', pos: [140, -120, 0] },
    { id: 'svc_santos', name: 'Santos Port Mechanics Bay', pos: [410, -1300, 0] },
    { id: 'svc_campinas', name: 'Campinas Performance Care', pos: [-1500, 720, 0] }
  ];
  const PARKING_BUILDINGS = [
    { id: 'pblk_sp', name: 'Downtown Multi-Level Garage', pos: [80, -80, 0], levels: 3, w: 28, d: 22 },
    { id: 'pblk_rio', name: 'Copacabana Park Deck', pos: [1860, 240, 0], levels: 2, w: 24, d: 18 }
  ];

  // 10 Petrol Bunks / Fuel Stations across cities & highway rest stops
  const PETROL_BUNKS = [
    { id: 'pb_sp_paulista', name: 'Posto Paulista Nitro', pos: [110, 24, 0] },
    { id: 'pb_dutra_mid', name: 'Posto Via Dutra KM-210', pos: [820, 200, 0] },
    { id: 'pb_rio_copa', name: 'Posto Copacabana Bay', pos: [1640, 326, 0] },
    { id: 'pb_santos', name: 'Posto Porto Santos', pos: [520, -1276, 0] },
    { id: 'pb_anchieta', name: 'Posto Anchieta Serra', pos: [265, -720, 0] },
    { id: 'pb_campinas', name: 'Posto Campinas Anhanguera', pos: [-1460, 826, 0] },
    { id: 'pb_curitiba', name: 'Posto Curitiba Sul', pos: [-1610, -1076, 0] },
    { id: 'pb_bh', name: 'Posto Pampulha BH', pos: [420, 1776, 0] },
    { id: 'pb_brasilia', name: 'Posto Eixo Brasília', pos: [-510, 1976, 0] },
    { id: 'pb_guarulhos', name: 'Posto Jet Fuel GRU', pos: [-380, -654, 0] }
  ];

  const RACE_ROUTES = {
    circuit: [[0, 0, 0], [200, 0, 0], [200, 200, 0], [0, 200, 0], [-200, 200, 0], [-200, 0, 0], [-200, -200, 0], [0, -200, 0]],
    sprint: [[0, 0, 0], [580, 120, 0], [1050, 240, 0], [1420, 310, 0], [1750, 350, 0]],
    drift: [[550, -1140, 0], [710, -1140, 0], [710, -1460, 0], [390, -1460, 0], [390, -1140, 0]],
    timetrial: [[0, 0, 0], [450, 1650, 0], [-550, 2000, 0], [-1500, 850, 0]],
    drag: [[-380, -680, 0], [0, -680, 0], [340, -680, 0], [630, -680, 0]],
    freeroam: [[0, 0, 0], [1050, 240, 0], [1750, 350, 0]]
  };

  const WORLD_REGIONS = WORLD_CITIES.map(hub => ({
    id: hub.id,
    name: hub.name,
    type: 'Brazil City Hub',
    pos: [hub.center[0], hub.center[1], 0],
    mode: 'freeroam',
    desc: hub.desc
  }));

  // 22-Mission GTA-Style Story Campaign (Rafael "Rafa" Silva, Tío Marco, Helena Vance, DJ Kaio, Viktor Moretti)
  const MISSIONS = [
    {
      id: 'courier_rush', chapter: 1, category: 'Courier', contact: 'Helena Vance',
      dialogue: 'Classic rush contract, Rafa — three priority express drops across Downtown blocks. Watch cross-traffic!',
      title: 'Courier Rush', type: 'COURIER', timeLimit: 95, rewardCredits: 35000, rewardXp: 420, wantedOnStart: 0,
      desc: 'Classic express courier run across 3 downtown blocks before time runs out.',
      startPos: [0, 0, 0], targets: [[160, 0, 0], [160, 160, 0], [-160, 160, 0]]
    },
    {
      id: 'story_01_arrival', chapter: 1, category: 'Career Progression', contact: 'Tío Marco',
      dialogue: 'Rafa, welcome back to São Paulo. Pick up your keys at Apex Exotics Paulista — your name is on the VIP list.',
      title: 'Paulista Arrival', type: 'CAREER', timeLimit: 90, rewardCredits: 25000, rewardXp: 350, wantedOnStart: 0,
      desc: 'Drive from Paulista Penthouse Garage to Apex Exotics Paulista Showroom.',
      startPos: [-80, 80, 0], targets: [[80, 80, 0]]
    },
    {
      id: 'story_02_courier', chapter: 1, category: 'Courier', contact: 'Helena Vance',
      dialogue: 'Clean handoff, Rafa. Three encrypted ledgers across Downtown before traffic closes the blocks.',
      title: 'Downtown Ledger Drop', type: 'COURIER', timeLimit: 110, rewardCredits: 38000, rewardXp: 450, wantedOnStart: 0,
      desc: 'Deliver encrypted syndicate ledgers across 3 Downtown checkpoints before time runs out.',
      startPos: [0, 0, 0], targets: [[160, 0, 0], [160, -160, 0], [-160, -160, 0]]
    },
    {
      id: 'story_03_parking', chapter: 1, category: 'Parking Challenge', contact: 'Tío Marco',
      dialogue: 'Ease into the Paulista Plaza underground bay and hold it dead still without scratching the carbon lip.',
      title: 'Plaza Precision Valet', type: 'PARKING', timeLimit: 85, parkHoldGoal: 2.0, minIntegrity: 0.90,
      rewardCredits: 32000, rewardXp: 400, wantedOnStart: 0,
      desc: 'Park cleanly inside Paulista Plaza Lot and hold steady (< 2 km/h) for 2 seconds.',
      startPos: [0, 0, 0], targets: [[-80, -80, 0]]
    },
    {
      id: 'story_04_street', chapter: 2, category: 'Street Racing', contact: 'DJ Kaio',
      dialogue: 'Midnight crowd on Avenida Paulista is waiting, Rafa. Show the local crew why they call you Apex.',
      title: 'Paulista Midnight Sprint', type: 'STREET RACE', timeLimit: 120, rewardCredits: 55000, rewardXp: 650, wantedOnStart: 1,
      desc: 'Sweep the 4-corner Downtown midnight circuit through Luxury Jardins at race pace.',
      startPos: [0, 0, 0], targets: [[320, 0, 0], [320, 320, 0], [0, 320, 0], [0, 0, 0]]
    },
    {
      id: 'story_05_drift', chapter: 2, category: 'Drift Challenge', contact: 'DJ Kaio',
      dialogue: 'Lock the rear diff at Santos Harbor, whip the tail around the pier corners, and light up the rubber.',
      title: 'Santos Harbor Drift Session', type: 'DRIFT', timeLimit: 135, targetDriftScore: 2800,
      rewardCredits: 62000, rewardXp: 700, wantedOnStart: 0,
      desc: 'Score 2,800+ Drift Points around Santos Port Docks corners.',
      startPos: [550, -1300, 0], targets: [[710, -1300, 0], [550, -1140, 0], [390, -1300, 0]]
    },
    {
      id: 'story_06_delivery', chapter: 2, category: 'Vehicle Delivery', contact: 'Helena Vance',
      dialogue: 'A buyer in Copacabana paid seven figures for an untouched arrival. Keep integrity above 90% on Via Dutra.',
      title: 'Copacabana Exotic Delivery', type: 'DELIVERY', timeLimit: 165, minIntegrity: 0.90,
      rewardCredits: 85000, rewardXp: 900, wantedOnStart: 0,
      desc: 'Deliver a showroom hypercar along Via Dutra to Copacabana Luxury Motors (>90% integrity).',
      startPos: [80, 80, 0], targets: [[820, 200, 0], [1700, 270, 0]]
    },
    {
      id: 'story_07_checkpoint', chapter: 3, category: 'Checkpoint Challenge', contact: 'Tío Marco',
      dialogue: 'ATC tower is offline for fifteen minutes. Thread every tarmac checkpoint along Guarulhos International.',
      title: 'GRU Tarmac Slalom', type: 'CHECKPOINT', timeLimit: 95, rewardCredits: 58000, rewardXp: 680, wantedOnStart: 0,
      desc: 'Clear all 5 Guarulhos runway & taxiway gates before airport security reopens.',
      startPos: [-420, -680, 0], targets: [[-180, -680, 0], [120, -680, 0], [450, -680, 0], [180, -745, 0], [-260, -755, 0]]
    },
    {
      id: 'story_08_stunt', chapter: 3, category: 'Stunt Challenge', contact: 'DJ Kaio',
      dialogue: 'Floor the nitro down Runway 09R and launch off the GRU steel kicker — give the drones a clean shot!',
      title: 'Guarulhos Runway Air Launch', type: 'STUNT', timeLimit: 100, targetJumpZ: 1.5,
      rewardCredits: 72000, rewardXp: 820, wantedOnStart: 0,
      desc: 'Hit the GRU Runway Launch Ramp at high speed and achieve 1.5m+ airtime.',
      startPos: [-320, -680, 0], targets: [[180, -680, 0]]
    },
    {
      id: 'mafia_heist', chapter: 3, category: 'Career Progression', contact: 'Viktor Moretti',
      dialogue: 'Feds hit the Paulista vault! Get me to the Santos cargo boat before the choppers pin us down, Rafa!',
      title: 'Paulista Mafia Vault Escape', type: 'MAFIA HEIST', timeLimit: 145, rewardCredits: 95000, rewardXp: 1100, wantedOnStart: 3,
      desc: 'Pick up Viktor Moretti at Paulista Safehouse, shake 3-star police patrols, and reach Santos Port Docks.',
      startPos: [0, 0, 0], targets: [[-140, 140, 0], [265, -720, 0], [550, -1300, 0]]
    },
    {
      id: 'steal_hypercar', chapter: 4, category: 'Vehicle Delivery', contact: 'Helena Vance',
      dialogue: 'The Rio Cartel Boss keeps a Chiron SS 300+ inside his Copacabana compound. Steal it and bring it to Campinas!',
      title: 'Grand Theft: Boss Bugatti', type: 'STEAL CAR', timeLimit: 175, rewardCredits: 140000, rewardXp: 1500, wantedOnStart: 4,
      stealCarId: 'bugatti_chiron_ss',
      desc: 'Steal the Cartel Boss Bugatti Chiron SS at Copacabana & drive it to Campinas Chop-Shop (Unlocks Chiron SS!).',
      startPos: [1750, 350, 0], targets: [[1820, 440, 0], [820, 200, 0], [0, 0, 0], [-1500, 850, 0]]
    },
    {
      id: 'story_11_offroad', chapter: 4, category: 'Off-Road Challenge', contact: 'Tío Marco',
      dialogue: 'No paved asphalt out here — take a lifted 4x4 or pickup across the Serra dirt trails toward Curitiba.',
      title: 'Serra Quarry Dirt Raid', type: 'OFF-ROAD', timeLimit: 150, rewardCredits: 78000, rewardXp: 880, wantedOnStart: 0,
      desc: 'Traverse rugged off-road quarry markers between Campinas Hills and Curitiba South.',
      startPos: [-1500, 850, 0], targets: [[-1550, 220, 0], [-1620, -450, 0], [-1650, -1100, 0]]
    },
    {
      id: 'story_12_transport', chapter: 4, category: 'Vehicle Transportation', contact: 'Viktor Moretti',
      dialogue: 'Syndicate hardware crates in the bed — steady throttle over the mountain crest from BH into Brasília.',
      title: 'Baja Convoy Syndicate Haul', type: 'TRANSPORT', timeLimit: 165, minIntegrity: 0.85,
      rewardCredits: 110000, rewardXp: 1200, wantedOnStart: 2,
      desc: 'Transport cartel crates from Belo Horizonte to Brasília Plaza keeping >85% integrity.',
      startPos: [450, 1800, 0], targets: [[-40, 1910, 0], [-550, 2000, 0]]
    },
    {
      id: 'story_13_timetrial', chapter: 5, category: 'Time Trial', contact: 'DJ Kaio',
      dialogue: 'Clock starts the second you clear Ponte Octávio Frias. Thread Túnel Serra das Araras flat out!',
      title: 'Tunnels & Bridges Time Trial', type: 'TIME TRIAL', timeLimit: 105, rewardCredits: 92000, rewardXp: 1050, wantedOnStart: 0,
      desc: 'Blast over Ponte Octávio Frias and through Túnel Serra das Araras to Copacabana before 105s.',
      startPos: [160, 0, 0], targets: [[410, 0, 0], [1080, 240, 0], [1750, 350, 0]]
    },
    {
      id: 'story_14_outlaw', chapter: 5, category: 'Highway Racing', contact: 'Helena Vance',
      dialogue: 'Police radar traps along Via Dutra trigger at 280. Let them watch your taillights vanish into Rio.',
      title: 'Via Dutra 280+ Outlaw', type: 'HIGHWAY RACE', timeLimit: 150, targetSpeedKmh: 280,
      rewardCredits: 125000, rewardXp: 1350, wantedOnStart: 3,
      desc: 'Race Via Dutra from São Paulo to Rio reaching 280+ km/h past radar traps.',
      startPos: [0, 0, 0], targets: [[820, 200, 0], [1750, 350, 0]]
    },
    {
      id: 'story_15_explore', chapter: 5, category: 'Exploration', contact: 'Tío Marco',
      dialogue: 'Take a grand tour across Brazil — inspect MASP Paulista, Copacabana Pier, and Brasília Congress Towers.',
      title: 'Brazil Grand Landmarks Tour', type: 'EXPLORATION', timeLimit: 260, rewardCredits: 98000, rewardXp: 1150, wantedOnStart: 0,
      desc: 'Visit São Paulo MASP, Rio Copacabana Pier, and Brasília Twin Towers.',
      startPos: [0, 0, 0], targets: [[0, -28, 0], [2020, 350, 0], [-550, 1840, 0]]
    },
    {
      id: 'story_16_special', chapter: 6, category: 'Special Racing Event', contact: 'DJ Kaio',
      dialogue: 'Invite-only Apex Championship. Three coastlines, one winner. Take the Koenigsegg bounty check home!',
      title: 'Apex Brasil Coast Invitational', type: 'SPECIAL EVENT', timeLimit: 220, rewardCredits: 165000, rewardXp: 1800, wantedOnStart: 1,
      desc: 'Conquer Paulista → Santos Industrial Port → Rio-Santos Coast → Copacabana Bay.',
      startPos: [0, 0, 0], targets: [[550, -1300, 0], [1220, -820, 0], [1750, 350, 0]]
    },
    {
      id: 'story_17_enforcer', chapter: 6, category: 'Courier', contact: 'Viktor Moretti',
      dialogue: 'A traitor bolted up Bandeirantes Highway with our cashbag. Cut him off at Campinas Tech Gate.',
      title: 'Bandeirantes Debt Intercept', type: 'INTERCEPT', timeLimit: 120, rewardCredits: 88000, rewardXp: 980, wantedOnStart: 2,
      desc: 'Run down the Bandeirantes Highway checkpoints to Campinas before the courier escapes.',
      startPos: [-200, 0, 0], targets: [[-720, 340, 0], [-1340, 850, 0], [-1500, 850, 0]]
    },
    {
      id: 'story_18_stunt_santos', chapter: 6, category: 'Stunt Challenge', contact: 'DJ Kaio',
      dialogue: 'Hit the container ramp on Pier 4 at Santos and clear the steel span!',
      title: 'Santos Container Quay Jump', type: 'STUNT', timeLimit: 90, targetJumpZ: 1.4,
      rewardCredits: 76000, rewardXp: 860, wantedOnStart: 0,
      desc: 'Launch off Santos Dock Container Jump and register 1.4m+ vertical clearance.',
      startPos: [440, -1300, 0], targets: [[620, -1300, 0]]
    },
    {
      id: 'story_19_park_gru', chapter: 7, category: 'Parking Challenge', contact: 'Helena Vance',
      dialogue: 'Private jet touches down in 90 seconds. Slip cleanly into Terminal VIP Parking Slot 1.',
      title: 'Jet Terminal VIP Valet', type: 'PARKING', timeLimit: 90, parkHoldGoal: 2.0, minIntegrity: 0.90,
      rewardCredits: 64000, rewardXp: 760, wantedOnStart: 0,
      desc: 'Park cleanly at GRU Terminal VIP Lot without damage and hold steady.',
      startPos: [0, -680, 0], targets: [[-260, -755, 0]]
    },
    {
      id: 'story_20_offroad_curitiba', chapter: 7, category: 'Off-Road Challenge', contact: 'Tío Marco',
      dialogue: 'Test suspension articulation across the Serra pine switchbacks near Curitiba.',
      title: 'Curitiba Serra Trail Run', type: 'OFF-ROAD', timeLimit: 130, rewardCredits: 84000, rewardXp: 920, wantedOnStart: 0,
      desc: 'Navigate the dirt bypasses and hit the Curitiba Hairpin Table.',
      startPos: [-1650, -1260, 0], targets: [[-1650, -990, 0], [-1490, -1100, 0]]
    },
    {
      id: 'story_21_escape', chapter: 7, category: 'Career Progression', contact: 'Viktor Moretti',
      dialogue: 'Five stars across the entire grid! Shake every chopper and SWAT unit off your radar and go dark!',
      title: '5-Star National Manhunt Escape', type: 'POLICE ESCAPE', timeLimit: 180, escapeRequired: true,
      rewardCredits: 180000, rewardXp: 2000, wantedOnStart: 5,
      desc: 'Evade the 5-star police & SWAT pursuit until your Wanted Level clears completely.',
      startPos: [0, 0, 0], targets: [[1080, 240, 0]]
    },
    {
      id: 'story_22_finale', chapter: 8, category: 'Career Progression', contact: 'Helena Vance',
      dialogue: 'This is the crown, Rafa. Bring the final syndicate vault key from Campinas into Brasília Sovereign Underground.',
      title: 'Apex Sovereign Finale', type: 'FINALE', timeLimit: 210, unlockCarId: 'lamborghini_urus',
      rewardCredits: 250000, rewardXp: 2500, wantedOnStart: 4,
      desc: 'Deliver the final vault key along BR-050 to Brasília Sovereign Underground (Unlocks Lamborghini Urus!).',
      startPos: [-1500, 850, 0], targets: [[-920, 1820, 0], [-550, 2000, 0], [-490, 1940, 0]]
    },
    {
      id: 'story_23_express', chapter: 2, category: 'Vehicle Delivery', contact: 'Tío Marco',
      dialogue: 'Fresh carbon aero prototype in Downtown. Express deliver it intact to Curitiba South Paddock.',
      title: 'Express Delivery: South Run', type: 'DELIVERY', timeLimit: 170, minIntegrity: 0.90,
      rewardCredits: 82000, rewardXp: 900, wantedOnStart: 0,
      desc: 'Express-deliver delicate prototype hardware from Paulista to Curitiba keeping >90% integrity.',
      startPos: [0, 0, 0], targets: [[-780, -480, 0], [-1650, -1100, 0]]
    },
    {
      id: 'story_24_airport', chapter: 3, category: 'Vehicle Delivery', contact: 'Helena Vance',
      dialogue: 'Charter cargo landed on Gate 2 at Guarulhos Airport. Pick up the case and haul it to Paulista Penthouse.',
      title: 'Airport Delivery Express', type: 'AIRPORT DELIVERY', timeLimit: 115, minIntegrity: 0.85,
      rewardCredits: 66000, rewardXp: 750, wantedOnStart: 0,
      desc: 'Pick up air freight at Guarulhos International Apron & deliver it safely to Downtown Paulista.',
      startPos: [-120, -760, 0], targets: [[180, -680, 0], [0, -320, 0], [-80, 80, 0]]
    },
    {
      id: 'story_25_coastal', chapter: 5, category: 'Street Racing', contact: 'DJ Kaio',
      dialogue: 'Sun over the Atlantic, open asphalt all the way from Santos Harbor to Copacabana Pier. Full throttle!',
      title: 'Coastal Road Challenge', type: 'COASTAL RACE', timeLimit: 155,
      rewardCredits: 105000, rewardXp: 1150, wantedOnStart: 0,
      desc: 'Run the scenic Rio-Santos Coastal Highway from Santos Port Docks to Copacabana Beachfront.',
      startPos: [550, -1300, 0], targets: [[1220, -820, 0], [1620, -260, 0], [1860, 240, 0]]
    },
    {
      id: 'story_26_precision', chapter: 4, category: 'Precision Driving', contact: 'Tío Marco',
      dialogue: 'Tight slalom gates through commercial shopping blocks — keep >95% integrity and park inside Bay 1.',
      title: 'Precision Driving Mastery', type: 'PRECISION DRIVING', timeLimit: 120, minIntegrity: 0.95, parkHoldGoal: 1.5,
      rewardCredits: 74000, rewardXp: 850, wantedOnStart: 0,
      desc: 'Thread commercial avenues with >=95% integrity and hold inside Downtown Plaza Bay.',
      startPos: [160, 160, 0], targets: [[80, 0, 0], [0, -160, 0], [-80, -80, 0]]
    }
  ];

  // Clean landscaped open hubs + lawns inside each city block (no cluttered buildings)
  // Structured 5x5 Downtown + District Architecture (Downtown, Luxury, Residential, Industrial, Airport)
  const CITY_BLOCKS = [];
  const SP_BLOCK_CENTERS = [-240, -80, 80, 240];
  for (let bxIdx = 0; bxIdx < SP_BLOCK_CENTERS.length; bxIdx++) {
    for (let byIdx = 0; byIdx < SP_BLOCK_CENTERS.length; byIdx++) {
      const cx = SP_BLOCK_CENTERS[bxIdx], cy = SP_BLOCK_CENTERS[byIdx];
      const coreDist = Math.max(Math.abs(cx), Math.abs(cy));
      let district = 'residential';
      if (coreDist <= 90) district = 'downtown';
      else if (cx > 0 && cy >= 0) district = 'luxury';
      else if (cy < -180 && cx >= -90) district = 'industrial';
      const isPark = (cx === -80 && cy === 240) || (cx === 240 && cy === -80);
      const buildings = [];
      if (!isPark && !(cx === -80 && cy === -80) && !(cx === 80 && cy === 80) && !(cx === -80 && cy === 80)) {
        const count = district === 'downtown' ? 4 : (district === 'industrial' ? 2 : 3);
        const offsets = count === 4 ? [[-34,-34],[34,-34],[-34,34],[34,34]] : (count === 3 ? [[-34,-26],[34,-26],[0,32]] : [[-26,0],[26,0]]);
        offsets.forEach(([ox, oy], bi) => {
          const w = district === 'downtown' ? 24 : (district === 'industrial' ? 32 : 20);
          const d = district === 'downtown' ? 24 : (district === 'industrial' ? 38 : 20);
          const h = district === 'downtown' ? (58 + ((bxIdx*7 + byIdx*11 + bi*17) % 72))
                  : (district === 'luxury' ? (28 + ((bi*13 + bxIdx*5) % 28))
                  : (district === 'industrial' ? (16 + (bi % 2) * 8) : (10 + ((bi*7 + byIdx*3) % 9))));
          const style = district === 'downtown' ? ((bi + bxIdx) % 3) : (district === 'luxury' ? 2 : (district === 'industrial' ? 3 : 1));
          buildings.push({ cx: cx + ox, cy: cy + oy, w, d, h, district, style });
        });
      }
      const hasShops = (district === 'downtown' || district === 'luxury') && !isPark;
      CITY_BLOCKS.push({ cx, cy, w: 132, d: 132, isPark, district, hasShops, buildings });
    }
  }
  for (const hub of WORLD_CITIES) {
    if (hub.isMainGrid) continue;
    const [cx, cy] = hub.center;
    const r = hub.gridR;
    const district = hub.id === 'santos' ? 'industrial' : (hub.id === 'rio' || hub.id === 'bh' ? 'luxury' : 'residential');
    for (const bx of [-r * 0.5, r * 0.5]) {
      for (const by of [-r * 0.5, r * 0.5]) {
        const isPark = (bx * by) > 0;
        const buildings = isPark ? [] : [
          { cx: cx + bx - 22, cy: cy + by - 20, w: 22, d: 22, h: district === 'luxury' ? 42 : (district === 'industrial' ? 18 : 14), district, style: district === 'industrial' ? 3 : 1 },
          { cx: cx + bx + 22, cy: cy + by + 20, w: 20, d: 20, h: district === 'luxury' ? 34 : (district === 'industrial' ? 14 : 11), district, style: 0 }
        ];
        CITY_BLOCKS.push({ cx: cx + bx, cy: cy + by, w: r * 0.78, d: r * 0.78, isPark, district, buildings });
      }
    }
  }
  const BUILDING_COLLIDERS = [];
  for (const blk of CITY_BLOCKS) for (const b of blk.buildings) BUILDING_COLLIDERS.push(b);

  const customRoadPolylines = [];

  const WEATHER_PRESETS = {
    Clear: { grip: 1.00, wetness: 0.0, fog: 0.00032, rain: 0, snow: 0, cloud: 0.35 },
    Cloudy: { grip: 0.94, wetness: 0.12, fog: 0.00068, rain: 0, snow: 0, cloud: 0.78 },
    LightRain: { grip: 0.78, wetness: 0.74, fog: 0.0011, rain: 165, snow: 0, cloud: 0.85 },
    Thunderstorm: { grip: 0.65, wetness: 0.96, fog: 0.0017, rain: 280, snow: 0, cloud: 0.95 },
    Snow: { grip: 0.52, wetness: 0.35, fog: 0.0015, rain: 0, snow: 220, cloud: 0.80 },
    Fog: { grip: 0.88, wetness: 0.25, fog: 0.0030, rain: 0, snow: 0, cloud: 0.88 }
  };

  // ---- Realistic Multi-Section Car Sculptor with Open Wheel Arches & True Model Silhouettes ----
  function computeSmoothNormals(verts, tris) {
    const n = new Float32Array(verts.length);
    for (let i = 0; i < tris.length; i += 3) {
      const i0 = tris[i]*3, i1 = tris[i+1]*3, i2 = tris[i+2]*3;
      const ux = verts[i1]-verts[i0], uy = verts[i1+1]-verts[i0+1], uz = verts[i1+2]-verts[i0+2];
      const vx = verts[i2]-verts[i0], vy = verts[i2+1]-verts[i0+1], vz = verts[i2+2]-verts[i0+2];
      const nx = uy*vz - uz*vy, ny = uz*vx - ux*vz, nz = ux*vy - uy*vx;
      n[i0]+=nx; n[i0+1]+=ny; n[i0+2]+=nz;
      n[i1]+=nx; n[i1+1]+=ny; n[i1+2]+=nz;
      n[i2]+=nx; n[i2+1]+=ny; n[i2+2]+=nz;
    }
    const out = [];
    for (let i = 0; i < n.length; i += 3) {
      const len = Math.hypot(n[i], n[i+1], n[i+2]) || 1;
      out.push(n[i]/len, n[i+1]/len, n[i+2]/len);
    }
    return out;
  }

  function addBox(verts, norms, tris, cx, cy, cz, hx, hy, hz) {
    const x0 = cx-hx, x1 = cx+hx, y0 = cy-hy, y1 = cy+hy, z0 = cz-hz, z1 = cz+hz;
    const q = (p0,p1,p2,p3,n) => {
      const b = verts.length / 3;
      verts.push(...p0, ...p1, ...p2, ...p3);
      for (let i = 0; i < 4; i++) norms.push(...n);
      tris.push(b, b+1, b+2, b, b+2, b+3);
    };
    q([x1,y0,z0],[x1,y1,z0],[x1,y1,z1],[x1,y0,z1],[1,0,0]);
    q([x0,y1,z0],[x0,y0,z0],[x0,y0,z1],[x0,y1,z1],[-1,0,0]);
    q([x0,y0,z0],[x1,y0,z0],[x1,y0,z1],[x0,y0,z1],[0,-1,0]);
    q([x1,y1,z0],[x0,y1,z0],[x0,y1,z1],[x1,y1,z1],[0,1,0]);
    q([x0,y0,z1],[x1,y0,z1],[x1,y1,z1],[x0,y1,z1],[0,0,1]);
    q([x0,y1,z0],[x1,y1,z0],[x1,y0,z0],[x0,y0,z0],[0,0,-1]);
  }

  function addCyl(verts, norms, tris, cx, cy, cz, r, w, segs, axis) {
    const base = verts.length / 3, hw = w * 0.5;
    for (let i = 0; i <= segs; i++) {
      const ang = (i / segs) * Math.PI * 2, c = Math.cos(ang), s = Math.sin(ang);
      if (axis === 0) {
        verts.push(cx - hw, cy + c*r, cz + s*r, cx + hw, cy + c*r, cz + s*r);
        norms.push(0, c, s, 0, c, s);
      } else {
        verts.push(cx + c*r, cy - hw, cz + s*r, cx + c*r, cy + hw, cz + s*r);
        norms.push(c, 0, s, c, 0, s);
      }
    }
    for (let i = 0; i < segs; i++) {
      const a = base + i*2, b = a+1, c = a+2, d = a+3;
      tris.push(a, c, b, b, c, d);
    }
  }

  function addExtrudedRings(sec, rings, closeEnds) {
    const b = sec.verts.length / 3;
    const ptsPerRing = rings[0].length;
    const tempV = [], tempT = [];
    for (const r of rings) for (const pt of r) tempV.push(...pt);
    for (let i = 0; i + 1 < rings.length; i++) {
      for (let k = 0; k < ptsPerRing; k++) {
        const kn = (k + 1) % ptsPerRing;
        const a = i*ptsPerRing + k, bIdx = (i+1)*ptsPerRing + k;
        const c = (i+1)*ptsPerRing + kn, d = i*ptsPerRing + kn;
        tempT.push(a, bIdx, c, a, c, d);
      }
    }
    if (closeEnds) {
      const fCenter = tempV.length / 3;
      let fx = 0, fy = 0, fz = 0;
      for (const pt of rings[0]) { fx += pt[0]; fy += pt[1]; fz += pt[2]; }
      tempV.push(fx/ptsPerRing + 0.02, fy/ptsPerRing, fz/ptsPerRing);
      for (let k = 0; k < ptsPerRing; k++) tempT.push(fCenter, (k + 1) % ptsPerRing, k);

      const bCenter = tempV.length / 3, last = rings[rings.length - 1], bOff = (rings.length - 1) * ptsPerRing;
      let bx = 0, by = 0, bz = 0;
      for (const pt of last) { bx += pt[0]; by += pt[1]; bz += pt[2]; }
      tempV.push(bx/ptsPerRing - 0.02, by/ptsPerRing, bz/ptsPerRing);
      for (let k = 0; k < ptsPerRing; k++) tempT.push(bCenter, bOff + k, bOff + ((k + 1) % ptsPerRing));
    }
    const norms = computeSmoothNormals(tempV, tempT);
    sec.verts.push(...tempV);
    sec.norms.push(...norms);
    for (const t of tempT) sec.tris.push(b + t);
  }

  function buildVehicleMeshPayload(car, prof, meshVersion) {
    const hl = car.length * 0.5, hw = car.width * 0.5, h = car.height;
    const rideOff = (prof.rideHeightMm || 0) * 0.001;
    const zClear = Math.max(0.08, 0.12 + rideOff);
    const frontX = car.wheelbase * (1 - car.frontBias);
    const rearX = -car.wheelbase * car.frontBias;
    const archR = car.tireR * 1.24;
    const sillInnerY = car.trackWidth * 0.5 - 0.21;
    const wide = prof.bodyKit === 2 ? 1.055 : 1.0;
    const sil = car.silhouette || 'lambo_wedge';
    const isJdmOrMuscle = sil === 'jdm_coupe' || sil === 'muscle';
    const isPorsche = sil === 'gt_rear';
    const isWedge = sil === 'lambo_wedge' || sil === 'pagani_twin';
    const isSuv = sil === 'suv_box' || sil === 'offroad_rig';
    const isPickup = sil === 'pickup_truck';
    const isSedan = sil === 'luxury_sedan';

    const sections = [];
    const mkSec = section => ({ section, verts: [], norms: [], tris: [] });
    const body = mkSec(0);

    // Compute exact wheel-arch cutout lift at any longitudinal x
    const wheelArchZ = x => {
      const df = Math.abs(x - frontX);
      if (df < archR) return car.tireR + Math.sqrt(Math.max(0, archR * archR - df * df)) * 0.94 + rideOff;
      const dr = Math.abs(x - rearX);
      if (dr < archR) return car.tireR + Math.sqrt(Math.max(0, archR * archR - dr * dr)) * 0.94 + rideOff;
      return zClear;
    };

    // Sculpted 30-station continuous automotive body with smooth curved shoulders, flared wheel arches & nose/tail domes
    const xStations = [];
    const steps = 30;
    for (let i = 0; i <= steps; i++) xStations.push(lerp(hl * 1.04, -hl * 1.03, i / steps));

    const bodyRings = xStations.map(x => {
      const u = clamp((hl * 1.04 - x) / (2.07 * hl), 0, 1); // 0=nose, 1=tail
      const zBotArch = wheelArchZ(x);
      const inArch = zBotArch > zClear + 0.035;
      const archFlare = (Math.exp(-((x - frontX) ** 2) / (archR * archR * 0.85)) + Math.exp(-((x - rearX) ** 2) / (archR * archR * 0.85))) * 0.045;
      const fenderBump = (Math.exp(-((x - frontX) ** 2) / 0.22) * (isPorsche ? 0.095 : 0.050)) +
                         (Math.exp(-((x - rearX) ** 2) / 0.26) * 0.065);
      const waistScallop = (!inArch && x < frontX - archR * 0.65 && x > rearX + archR * 0.65 && !isJdmOrMuscle) ? 0.90 : 1.0;
      const noseRound = u < 0.14 ? Math.sin((u / 0.14) * Math.PI * 0.5) * 0.36 + 0.64 : 1.0;
      const tailRound = u > 0.88 ? Math.sin(((1 - u) / 0.12) * Math.PI * 0.5) * 0.24 + 0.76 : 1.0;
      const latHalf = hw * wide * noseRound * tailRound * waistScallop + archFlare * (inArch ? 0.6 : 0.25);
      const lowerEdgeY = inArch ? sillInnerY * 0.88 : latHalf * 0.89;

      let deckZ;
      if (u < 0.27) {
        const s0 = isWedge ? 0.16 : (isSuv || isPickup ? 0.44 : (isJdmOrMuscle || isSedan ? 0.38 : 0.25));
        deckZ = zClear + h * lerp(s0, (isSuv || isPickup || isSedan) ? 0.58 : (isJdmOrMuscle ? 0.55 : 0.48), smoothstep(u / 0.27));
      } else if (u < 0.74) {
        deckZ = zClear + h * lerp((isSuv || isPickup || isSedan) ? 0.58 : (isJdmOrMuscle ? 0.55 : 0.48), isPickup && u > 0.55 ? 0.48 : 0.57, (u - 0.27) / 0.47);
      } else {
        deckZ = zClear + h * lerp(isPickup ? 0.48 : 0.57, (isSuv || isPickup) ? 0.50 : (isJdmOrMuscle ? 0.49 : 0.51), smoothstep((u - 0.74) / 0.26));
      }
      const centerDip = (isPorsche || sil === 'pagani_twin') && u < 0.28 ? -0.05 : (sil === 'muscle' && u > 0.08 && u < 0.30 ? 0.05 : 0.0);
      const shZ = deckZ + fenderBump;
      const midZ = lerp(zBotArch, shZ, 0.54);

      // Smooth cosine-blended 16-point cross-section (curved tumblehome & rounded beltline)
      return [
        [x, -lowerEdgeY, zBotArch],
        [x, -lerp(lowerEdgeY, latHalf, 0.78), lerp(zBotArch, midZ, 0.38)],
        [x, -latHalf, midZ],
        [x, -latHalf * 0.96, lerp(midZ, shZ, 0.48)],
        [x, -latHalf * 0.84, lerp(midZ, shZ, 0.86)],
        [x, -latHalf * 0.60, shZ + 0.015],
        [x, -latHalf * 0.28, deckZ + centerDip + 0.032],
        [x,  0.0,            deckZ + centerDip + 0.038],
        [x,  latHalf * 0.28, deckZ + centerDip + 0.032],
        [x,  latHalf * 0.60, shZ + 0.015],
        [x,  latHalf * 0.84, lerp(midZ, shZ, 0.86)],
        [x,  latHalf * 0.96, lerp(midZ, shZ, 0.48)],
        [x,  latHalf, midZ],
        [x,  lerp(lowerEdgeY, latHalf, 0.78), lerp(zBotArch, midZ, 0.38)],
        [x,  lowerEdgeY, zBotArch],
        [x,  0.0, zClear + 0.01]
      ];
    });
    addExtrudedRings(body, bodyRings, true);

    // Sleek Smooth Fastback / SUV / Pickup / Sedan Canopy
    const cabFwdX = isPickup ? hl * 0.24 : (isSuv || isSedan || isJdmOrMuscle ? hl * 0.26 : (sil === 'hyper_w16' || sil === 'pagani_twin' ? hl * 0.36 : hl * 0.32));
    const cabPeakX = isPickup ? hl * 0.04 : (isJdmOrMuscle ? -hl * 0.05 : -hl * 0.02);
    const cabRearX = isPickup ? -hl * 0.18 : (isSuv ? -hl * 0.90 : (isSedan ? -hl * 0.74 : (isPorsche ? -hl * 0.88 : (isJdmOrMuscle ? -hl * 0.58 : -hl * 0.82))));
    const roofZ = zClear + h * car.cabinScale;
    const cabStations = [];
    for (let i = 0; i <= 10; i++) {
      const t = i / 10;
      const cx = lerp(cabFwdX, cabRearX, t);
      const slopeCurve = t < 0.38
        ? Math.sin((t / 0.38) * Math.PI * 0.5)
        : (t > 0.65 ? Math.cos(((t - 0.65) / 0.35) * Math.PI * 0.5) * (isJdmOrMuscle ? 0.86 : 1.0) : 1.0);
      const zB = zClear + h * lerp(0.47, 0.53, t);
      const zT = lerp(zB + 0.04, roofZ, slopeCurve);
      const wB = hw * lerp(0.75, 0.72, Math.abs(t - 0.45));
      const wT = hw * lerp(0.60, 0.51, slopeCurve);
      cabStations.push([
        [cx, -wB, zB],
        [cx, -lerp(wB, wT, 0.45), lerp(zB, zT, 0.48)],
        [cx, -wT * 0.76, lerp(zB, zT, 0.88)],
        [cx, -wT * 0.36, zT + 0.02],
        [cx,  0.0,       zT + 0.032],
        [cx,  wT * 0.36, zT + 0.02],
        [cx,  wT * 0.76, lerp(zB, zT, 0.88)],
        [cx,  lerp(wB, wT, 0.45), lerp(zB, zT, 0.48)],
        [cx,  wB, zB]
      ]);
    }
    addExtrudedRings(body, cabStations, true);

    // Aerodynamic Wing Mirrors + Bugatti C-Loop / Hypercar Roof Scoop / Shark Fin
    addBox(body.verts, body.norms, body.tris, cabFwdX - 0.14, -hw * 0.94, zClear + h * 0.56, 0.08, 0.11, 0.026);
    addBox(body.verts, body.norms, body.tris, cabFwdX - 0.14,  hw * 0.94, zClear + h * 0.56, 0.08, 0.11, 0.026);
    if (car.class === 'Hypercar') {
      addBox(body.verts, body.norms, body.tris, -hl * 0.25, 0, roofZ + 0.025, 0.36, 0.14, 0.04);
    }
    if (car.id === 'koenigsegg_jesko') {
      addBox(body.verts, body.norms, body.tris, -hl * 0.52, 0, roofZ * 0.86, 0.42, 0.018, 0.13);
    }
    sections.push(body);

    // Curved Panoramic Glass Canopy (Inset flush just outside paint pillars for windshield/windows)
    const glass = mkSec(1);
    addExtrudedRings(glass, cabStations.map(ring => ring.map((pt, k) => {
      if (k === 0 || k === 8) return [pt[0], pt[1] * 0.98, pt[2]];
      return [pt[0] + (pt[0] > cabPeakX ? 0.05 : -0.04), pt[1] * 1.025, pt[2] - 0.008];
    })), true);
    sections.push(glass);

    // Cockpit Interior & Sport Seats
    const interior = mkSec(2);
    addBox(interior.verts, interior.norms, interior.tris, -0.10, 0, zClear + 0.14, 0.85, hw * 0.66, 0.035);
    addBox(interior.verts, interior.norms, interior.tris, 0.52, 0, zClear + h * 0.42, 0.20, hw * 0.65, 0.13);
    addBox(interior.verts, interior.norms, interior.tris, 0.05, 0, zClear + 0.30, 0.55, 0.11, 0.13);
    sections.push(interior);

    const seats = mkSec(4);
    for (const sy of [-0.34, 0.34]) {
      addBox(seats.verts, seats.norms, seats.tris, -0.15, sy, zClear + 0.24, 0.23, 0.20, 0.055);
      addBox(seats.verts, seats.norms, seats.tris, -0.35, sy, zClear + 0.52, 0.055, 0.19, 0.26);
    }
    sections.push(seats);

    // Carbon Wheelhouse Arches, Front Splitter, Grille, Side Aero Skirts & Multi-Fin Rear Diffuser
    const kit = mkSec(5);
    for (const ax of [frontX, rearX]) {
      for (const side of [-1, 1]) {
        addCyl(kit.verts, kit.norms, kit.tris, ax, side * (sillInnerY + 0.03), car.tireR + rideOff, car.tireR * 1.15, 0.24, 18, 1);
      }
    }
    // Front Intercooler Grille + Carbon Splitter + Bumper Upgrades (0..3)
    addBox(kit.verts, kit.norms, kit.tris, hl * 1.03, 0, zClear + 0.08, 0.04, hw * 0.54, 0.065);
    const bmp = prof.bumper || 0;
    addBox(kit.verts, kit.norms, kit.tris, hl * 1.01, 0, zClear + 0.01, bmp >= 2 ? 0.22 : 0.16, hw * (bmp >= 1 ? 0.98 : 0.94) * wide, 0.022);
    if (bmp >= 2) {
      addBox(kit.verts, kit.norms, kit.tris, hl * 1.04, -hw * 0.88 * wide, zClear + 0.12, 0.08, 0.05, 0.09);
      addBox(kit.verts, kit.norms, kit.tris, hl * 1.04,  hw * 0.88 * wide, zClear + 0.12, 0.08, 0.05, 0.09);
    }
    if (bmp >= 3 || sil === 'offroad_rig' || isPickup) {
      addBox(kit.verts, kit.norms, kit.tris, hl * 1.06, 0, zClear + 0.26, 0.05, hw * 0.65, 0.14);
    }
    if (sil === 'offroad_rig') {
      addBox(kit.verts, kit.norms, kit.tris, cabFwdX - 0.12, 0, roofZ + 0.06, 0.06, hw * 0.56, 0.045);
      addCyl(kit.verts, kit.norms, kit.tris, -hl * 1.04, 0, zClear + h * 0.44, car.tireR * 0.82, 0.22, 18, 0);
    }
    if (isPickup) {
      addBox(kit.verts, kit.norms, kit.tris, -hl * 0.56, -hw * 0.86, zClear + h * 0.56, hl * 0.38, 0.05, 0.05);
      addBox(kit.verts, kit.norms, kit.tris, -hl * 0.56,  hw * 0.86, zClear + h * 0.56, hl * 0.38, 0.05, 0.05);
    }
    // Side Skirts + Engine Side Intakes
    addBox(kit.verts, kit.norms, kit.tris, (frontX + rearX) * 0.5, -hw * 0.94 * wide, zClear + 0.02, car.wheelbase * 0.30, 0.08, 0.022);
    addBox(kit.verts, kit.norms, kit.tris, (frontX + rearX) * 0.5,  hw * 0.94 * wide, zClear + 0.02, car.wheelbase * 0.30, 0.08, 0.022);
    // Rear Carbon Diffuser + Vertical Strakes
    addBox(kit.verts, kit.norms, kit.tris, -hl * 1.01, 0, zClear + 0.05, 0.12, hw * 0.78, 0.04);
    for (let dy = -0.58; dy <= 0.59; dy += 0.29) {
      addBox(kit.verts, kit.norms, kit.tris, -hl * 1.03, dy * hw, zClear + 0.09, 0.11, 0.016, 0.085);
    }
    if (car.id === 'bugatti_chiron_ss') {
      addBox(kit.verts, kit.norms, kit.tris, hl * 1.02, 0, zClear + 0.17, 0.05, 0.22, 0.12);
    }
    sections.push(kit);

    // Model-Specific Spoiler / Active Rear Wing
    if (prof.spoiler > 0 || isPorsche || sil === 'hyper_w16' || car.id === 'lambo_huracan_sto') {
      const wing = mkSec(6);
      if (prof.spoiler === 1 && !isPorsche && car.id !== 'koenigsegg_jesko') {
        addBox(wing.verts, wing.norms, wing.tris, -hl * 0.95, 0, zClear + h * 0.55, 0.10, hw * 0.78, 0.024);
      } else {
        const wz = zClear + h * (isPorsche || car.id === 'koenigsegg_jesko' || prof.spoiler === 3 ? 0.93 : 0.82);
        addBox(wing.verts, wing.norms, wing.tris, -hl * 0.96, 0, wz, 0.18, hw * 0.94, 0.022);
        addBox(wing.verts, wing.norms, wing.tris, -hl * 0.96, -hw * 0.94, wz, 0.21, 0.014, 0.12);
        addBox(wing.verts, wing.norms, wing.tris, -hl * 0.96,  hw * 0.94, wz, 0.21, 0.014, 0.12);
        addBox(wing.verts, wing.norms, wing.tris, -hl * 0.90, -0.34, (wz + zClear + h * 0.52) * 0.5, 0.06, 0.016, 0.19);
        addBox(wing.verts, wing.norms, wing.tris, -hl * 0.90,  0.34, (wz + zClear + h * 0.52) * 0.5, 0.06, 0.016, 0.19);
      }
      sections.push(wing);
    }

    // Model-Specific Exhaust Signature (Pagani 4-pipe cluster / Lambo center hex / Quad corner pipes)
    const exhaust = mkSec(7);
    const tips = [];
    const addTip = (y, zOff) => {
      addCyl(exhaust.verts, exhaust.norms, exhaust.tris, -hl - 0.02, y, zClear + zOff, 0.048, 0.13, 14, 0);
      tips.push([-hl - 0.09, y, zClear + zOff]);
    };
    if (car.id === 'pagani_huayra_r') {
      addTip(-0.07, 0.34); addTip(0.07, 0.34); addTip(-0.07, 0.23); addTip(0.07, 0.23);
    } else if (sil === 'lambo_wedge' || prof.exhaust === 3) {
      addTip(-0.11, 0.30); addTip(0.11, 0.30);
    } else if (prof.exhaust === 1) {
      addTip(-0.56, 0.12); addTip(0.56, 0.12);
    } else {
      addTip(-0.62, 0.12); addTip(-0.49, 0.12); addTip(0.49, 0.12); addTip(0.62, 0.12);
    }
    if (car.id === 'bugatti_chiron_ss') {
      addBox(exhaust.verts, exhaust.norms, exhaust.tris, -0.05, -hw * 0.89, zClear + h * 0.55, 0.56, 0.02, 0.14);
      addBox(exhaust.verts, exhaust.norms, exhaust.tris, -0.05,  hw * 0.89, zClear + h * 0.55, 0.56, 0.02, 0.14);
    }
    sections.push(exhaust);

    // Signature Headlights (Lambo Y-DRL, Bugatti 4-LED pods, JDM Projector Bars)
    const head = mkSec(8);
    if (sil === 'lambo_wedge') {
      addBox(head.verts, head.norms, head.tris, hl * 0.94, -hw * 0.62, zClear + h * 0.28, 0.11, 0.14, 0.022);
      addBox(head.verts, head.norms, head.tris, hl * 0.94,  hw * 0.62, zClear + h * 0.28, 0.11, 0.14, 0.022);
    } else {
      addBox(head.verts, head.norms, head.tris, hl * 0.96, -hw * 0.64, zClear + h * 0.30, 0.06, 0.19, 0.028);
      addBox(head.verts, head.norms, head.tris, hl * 0.96,  hw * 0.64, zClear + h * 0.30, 0.06, 0.19, 0.028);
    }
    sections.push(head);

    // Signature Taillights (GT-R Quad Circles, Bugatti Lightbar, Lambo Y-blades)
    const tail = mkSec(9);
    if (car.id === 'nissan_gtr_nismo') {
      for (const ty of [-hw * 0.72, -hw * 0.52, hw * 0.52, hw * 0.72]) {
        addCyl(tail.verts, tail.norms, tail.tris, -hl * 1.00, ty, zClear + h * 0.44, 0.068, 0.04, 16, 0);
      }
    } else if (car.id === 'bugatti_chiron_ss' || car.id === 'porsche_911_gt3rs') {
      addBox(tail.verts, tail.norms, tail.tris, -hl * 1.00, 0, zClear + h * 0.42, 0.03, hw * 0.76, 0.024);
    } else {
      addBox(tail.verts, tail.norms, tail.tris, -hl * 1.00, -hw * 0.62, zClear + h * 0.42, 0.035, 0.24, 0.028);
      addBox(tail.verts, tail.norms, tail.tris, -hl * 1.00,  hw * 0.62, zClear + h * 0.42, 0.035, 0.24, 0.028);
    }
    sections.push(tail);

    const ind = mkSec(10);
    addBox(ind.verts, ind.norms, ind.tris, hl * 0.96, -hw * 0.80, zClear + h * 0.28, 0.03, 0.07, 0.020);
    addBox(ind.verts, ind.norms, ind.tris, hl * 0.96,  hw * 0.80, zClear + h * 0.28, 0.03, 0.07, 0.020);
    addBox(ind.verts, ind.norms, ind.tris, -hl * 1.00, -hw * 0.78, zClear + h * 0.39, 0.03, 0.07, 0.020);
    addBox(ind.verts, ind.norms, ind.tris, -hl * 1.00,  hw * 0.78, zClear + h * 0.39, 0.03, 0.07, 0.020);
    sections.push(ind);

    if (prof.neon) {
      const neon = mkSec(11);
      addBox(neon.verts, neon.norms, neon.tris, 0, -hw * 0.84, zClear + 0.01, car.wheelbase * 0.42, 0.025, 0.015);
      addBox(neon.verts, neon.norms, neon.tris, 0,  hw * 0.84, zClear + 0.01, car.wheelbase * 0.42, 0.025, 0.015);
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
      // Rounded tire tread + curved sidewalls (3-band rubber contour) + inner wheel barrel
      addCyl(tire.verts, tire.norms, tire.tris, 0, 0, 0, car.tireR, 0.24, 32, 1);
      addCyl(tire.verts, tire.norms, tire.tris, 0, 0, 0, car.tireR * 0.95, 0.295, 32, 1);
      addCyl(tire.verts, tire.norms, tire.tris, 0, 0, 0, car.tireR * 0.69, 0.26, 28, 1);
      // Outer metallic lip + sculpted twin spokes + center hub + drilled rotor + caliper
      const side = isLeft ? -0.128 : 0.128;
      addCyl(rim.verts, rim.norms, rim.tris, 0, side * 0.92, 0, car.tireR * 0.72, 0.032, 28, 1);
      addCyl(rim.verts, rim.norms, rim.tris, 0, side * 0.88, 0, car.tireR * 0.18, 0.045, 16, 1);
      for (let i = 0; i < spokes; i++) {
        const a = (2 * Math.PI * i) / spokes;
        const dx = Math.cos(a) * car.tireR * 0.42, dz = Math.sin(a) * car.tireR * 0.42;
        addBox(rim.verts, rim.norms, rim.tris, dx * 0.72, side, dz * 0.72, car.tireR * 0.24, 0.012, 0.016);
        addBox(rim.verts, rim.norms, rim.tris, Math.cos(a + 0.14) * car.tireR * 0.40, side, Math.sin(a + 0.14) * car.tireR * 0.40, car.tireR * 0.16, 0.010, 0.012);
      }
      addCyl(brk.verts, brk.norms, brk.tris, 0, isLeft ? 0.04 : -0.04, 0, car.tireR * 0.49, 0.032, 22, 1);
      addBox(brk.verts, brk.norms, brk.tris, -car.tireR * 0.36, isLeft ? -0.04 : 0.04, car.tireR * 0.12, 0.075, 0.042, 0.11);
      wheels.push([tire, rim, brk]);
    }

    return {
      meshVersion, wheelbase: car.wheelbase, frontWeightBias: car.frontBias,
      trackWidth: car.trackWidth, tireRadius: car.tireR,
      steeringWheelPivot: [0.32, -0.36, 0.74], exhaustTips: tips,
      chassisSections: sections, steeringWheelMesh: swMesh, wheels
    };
  }

  // ---- Profiles, Rivals, Civilian Traffic & Player Progression ----
  const profiles = {};
  function ensureProfileFor(c) {
    if (profiles[c.id]) return profiles[c.id];
    profiles[c.id] = {
      paint: [...c.paint], finish: c.finish, bodyKit: 1, bumper: 0,
      spoiler: (c.class === 'Hypercar' || c.class === 'Racing Car' || c.hp >= 600) ? 2 : 0,
      rimStyle: 1, tire: c.class === 'Drift Car' ? 4 : 1, exhaust: 2, decal: 0,
      neon: false, neonColor: [0, 0.85, 1, 1], tint: 0.40, rideHeightMm: 0, camber: -1.2,
      engStage: 0, turboStage: 0, brakeStage: 0, transStage: 0, suspStage: 0,
      finalDrive: 1.0, brakeBias: 0.64, diffLock: c.class === 'Drift Car' ? 0.98 : 0.48
    };
    return profiles[c.id];
  }
  CATALOG.forEach(ensureProfileFor);

  const aiRivals = [
    { name: 'Chiron_SS300', car: 'Bugatti Chiron SS', wpIdx: 1, pos: [60, 0, 0], yawDeg: 0, speedMs: 32, spin: 0, lap: 1, color: [0.08, 0.12, 0.22, 1] },
    { name: 'Pagani_Zonda', car: 'Pagani Huayra R', wpIdx: 2, pos: [140, 0, 0], yawDeg: 0, speedMs: 30, spin: 0, lap: 1, color: [0.14, 0.42, 0.88, 1] },
    { name: 'Lambo_V12', car: 'Lamborghini Revuelto', wpIdx: 3, pos: [320, 40, 0], yawDeg: 90, speedMs: 31, spin: 0, lap: 1, color: [0.96, 0.36, 0.04, 1] },
    { name: 'Corvette_Z06', car: 'Corvette C8 Z06', wpIdx: 4, pos: [320, 140, 0], yawDeg: 90, speedMs: 28, spin: 0, lap: 1, color: [0.94, 0.76, 0.08, 1] },
    { name: 'Nismo_R35', car: 'Nissan GT-R Nismo', wpIdx: 5, pos: [260, 320, 0], yawDeg: 180, speedMs: 27, spin: 0, lap: 1, color: [0.80, 0.82, 0.86, 1] }
  ];

  const TRAFFIC_COLORS = [
    [0.78, 0.80, 0.84, 1], [0.16, 0.20, 0.28, 1], [0.58, 0.14, 0.16, 1],
    [0.20, 0.34, 0.48, 1], [0.85, 0.85, 0.88, 1], [0.28, 0.30, 0.34, 1]
  ];
  const trafficCars = [];
  for (let i = 0; i < 42; i++) {
    const hub = WORLD_CITIES[i % WORLD_CITIES.length];
    const axis = i % 2 === 0 ? 'x' : 'y';
    const laneCoord = (axis === 'x' ? hub.center[1] : hub.center[0]);
    const dir = (i % 4 < 2) ? 1 : -1;
    const laneOffset = dir * 4.2;
    const prog = (axis === 'x' ? hub.center[0] : hub.center[1]) - hub.gridR + ((i * 53) % (hub.gridR * 2));
    let px = axis === 'x' ? prog : (laneCoord + laneOffset);
    let py = axis === 'x' ? (laneCoord - laneOffset) : prog;
    if (Math.hypot(px, py) < 22) px += 48; // Prevent spawn inside player car
    trafficCars.push({
      hub, axis, laneCoord, dir, laneOffset, prog, laneShift: 0,
      minP: (axis === 'x' ? hub.center[0] : hub.center[1]) - hub.gridR,
      maxP: (axis === 'x' ? hub.center[0] : hub.center[1]) + hub.gridR,
      pos: [px, py, 0.04],
      yawDeg: axis === 'x' ? (dir > 0 ? 0 : 180) : (dir > 0 ? 90 : -90),
      speedMs: 12.5 + (i % 5) * 1.4,
      spin: 0, braking: false, color: TRAFFIC_COLORS[i % TRAFFIC_COLORS.length]
    });
  }

  // Airport Ground Support Vehicles along Guarulhos Taxiway (Y = -745)
  const airportVehicles = [
    { pos: [-320, -745, 0.04], dir: 1, prog: -320, minP: -440, maxP: 620, speedMs: 9.5, spin: 0 },
    { pos: [280, -745, 0.04], dir: -1, prog: 280, minP: -440, maxP: 620, speedMs: 10.5, spin: 0 }
  ];

  // Animated 3D Characters (Pedestrians, Crosswalk Walkers, Mafia Contacts, Police Officers)
  const NPC_SHIRTS = [[0.85,0.22,0.22,1],[0.16,0.52,0.88,1],[0.92,0.74,0.18,1],[0.88,0.88,0.92,1],[0.20,0.68,0.42,1],[0.10,0.10,0.14,1]];
  const npcs = [];
  for (let i = 0; i < 53; i++) {
    const hub = WORLD_CITIES[i % WORLD_CITIES.length];
    const isCrosswalk = i >= 45;
    const isMafia = !isCrosswalk && (i === 1 || i === 8 || i === 15);
    const isPolice = !isCrosswalk && i % 7 === 0 && !isMafia;
    const ang = (i * 1.9);
    let ox, oy;
    if (isCrosswalk) {
      const cwIdx = i - 45;
      ox = (cwIdx % 2 === 0 ? -160 : 160) + 13.5;
      oy = ((cwIdx % 4 < 2) ? -14 : 14);
    } else {
      ox = isMafia ? -140 : (hub.center[0] + Math.cos(ang) * (28 + (i % 6) * 18));
      oy = isMafia ? 140 : (hub.center[1] + Math.sin(ang) * (28 + (i % 5) * 18));
    }
    npcs.push({
      id: i, homeX: ox, homeY: oy, pos: [ox, oy, 0.04], yawDeg: isCrosswalk ? 90 : (i * 47) % 360,
      walkPhase: i * 0.7, speed: isMafia ? 0.0 : (isCrosswalk ? 1.8 : 1.1 + (i % 3) * 0.35),
      isCrosswalk, crossDir: 1,
      role: isMafia ? 'mafia' : (isPolice ? 'police' : 'citizen'),
      shirt: isMafia ? [0.08, 0.08, 0.11, 1] : (isPolice ? [0.10, 0.22, 0.56, 1] : NPC_SHIRTS[i % NPC_SHIRTS.length]),
      pants: [0.14, 0.16, 0.22, 1]
    });
  }

  // Parked Vehicles inside Parking Lots & Dealership Forecourts (All enterable on-foot!)
  const parkedCars = [];
  const PARKED_MODELS = ['lambo_huracan_sto', 'chevy_corvette_z06', 'nissan_gtr_nismo', 'mercedes_s63_amg', 'mercedes_g63_amg', 'ford_raptor_r'];
  PARKING_LOTS.forEach((lot, lIdx) => {
    for (let s = 0; s < 3; s++) {
      parkedCars.push({
        id: `pk_${lIdx}_${s}`,
        carId: PARKED_MODELS[(lIdx + s) % PARKED_MODELS.length],
        pos: [lot.pos[0] + (s - 1) * 5.2, lot.pos[1] - 4.0, 0.04],
        yawDeg: 90,
        color: TRAFFIC_COLORS[(lIdx * 3 + s) % TRAFFIC_COLORS.length]
      });
    }
  });

  // Emergency Ambulance / Fire Rescue Unit
  const emergencyUnits = [
    { pos: [-160, 0, 0.04], yawDeg: 0, speedMs: 19, spin: 0, role: 'ambulance', axis: 'x', laneCoord: 0, prog: -160, minP: -320, maxP: 320, dir: 1 },
    { pos: [1750, 250, 0.04], yawDeg: 90, speedMs: 18, spin: 0, role: 'ambulance', axis: 'y', laneCoord: 1750, prog: 250, minP: 170, maxP: 530, dir: 1 }
  ];

  // Police Pursuit Cruisers & Heavy SWAT SUV
  const policeCars = [
    { pos: [160, 160, 0.04], yawDeg: 0, speedMs: 24, spin: 0, isSwat: false },
    { pos: [1680, 320, 0.04], yawDeg: 180, speedMs: 25, spin: 0, isSwat: false },
    { pos: [-160, -160, 0.04], yawDeg: 90, speedMs: 27, spin: 0, isSwat: true }
  ];

  const ACHIEVEMENTS_DEF = [
    { id: 'ach_first_win', title: 'Horizon Victor', desc: 'Win your first race event', check: s => s.wins >= 1 },
    { id: 'ach_first_mission', title: 'Made in Paulista', desc: 'Complete your first Story Mission', check: s => s.missionsDone >= 1 },
    { id: 'ach_five_missions', title: 'Cartel Operator', desc: 'Complete 5 Story Missions', check: s => s.missionsDone >= 5 },
    { id: 'ach_speed_300', title: 'Terminal Velocity', desc: 'Reach 300+ km/h on the highway', check: (s, spd) => spd >= 300 },
    { id: 'ach_evade_cops', title: 'Ghost of São Paulo', desc: 'Escape an active Police pursuit', check: s => s.escapedCops >= 1 },
    { id: 'ach_garage_owner', title: 'Real Estate Mogul', desc: 'Own 2+ Safehouse Garages', check: s => s.ownedGarages.length >= 2 },
    { id: 'ach_stunt_air', title: 'Zero Gravity', desc: 'Clear 1.5m+ on a Stunt Ramp', check: s => s.car.maxJumpZ >= 1.5 },
    { id: 'ach_on_foot', title: 'Streetwise', desc: 'Step out and explore on foot', check: s => s.hasWalked }
  ];

  const sim = {
    screen: 'drive',
    menuActive: true,
    raceMode: 'freeroam',
    activeCityName: 'São Paulo — Downtown 5x5 Core',
    weather: 'Clear',
    timeOfDay: 15.5,
    worldTime: 0,
    signalPhase: 'EW',
    gpsTarget: [1750, 350, 0],
    wantedStars: 0,
    wantedState: 'NONE', // 'NONE' | 'PURSUIT' | 'SEARCHING'
    wantedTimer: 0,
    escapedCops: 0,
    hasWalked: false,
    onFoot: false,
    playerChar: { pos: [0, -5, 0.04], yawDeg: 0, walkPhase: 0, sprinting: false, animSpeed: 0 },
    interactPrompt: null,
    dialogueBanner: null,
    dialogueTimer: 0,
    completedMissions: [],
    completedRaces: [],
    ownedGarages: ['gar_sp'],
    unlockedAchievements: [],
    hasExistingSave: false,
    controls: { steerSensitivity: 0.55, steerLinearity: 1.85, brakePower: 1.22, stabilityAssist: true },
    credits: 1250000,
    xp: 0,
    level: 1,
    wins: 0,
    missionsDone: 0,
    selectedId: 'lambo_huracan_sto',
    compareId: 'bugatti_chiron_ss',
    meshVersion: 1,
    useMph: false,
    absOn: true,
    tcsOn: true,
    camMode: 0,
    camFov: 64,
    camPos: [-5.6, 0, 2.0],
    camRot: [0, 0, 0, 1],
    lookYaw: 0,
    lookPitch: 0,
    showroom: { orbitYaw: 35, orbitPitch: 14, zoom: 4.9, turntableYaw: 0, autoRotate: true, interior: false, interiorAlpha: 0 },
    input: { throttle: 0, brake: 0, steer: 0, handbrake: false, nitro: false, horn: false },
    car: {
      pos: [0, 0, 0.04], yawDeg: 0, pitchDeg: 0, rollDeg: 0, vx: 0, vy: 0, vz: 0, yawRate: 0,
      speedMs: 0, rpm: 950, gear: 1, manualMode: false, turboBar: 0, nitro: 1.0, nitroActive: false,
      fuel: 0.92, refueling: false, stopHoldTimer: 0, brakePressure: 0, hornActive: false,
      airTime: 0, maxJumpZ: 0, crashImpulse: 0,
      driftAngle: 0, drifting: false, driftScore: 0, steerSmoothed: 0, wheelSpin: [0, 0, 0, 0],
      headLow: false, headHigh: false, leftInd: false, rightInd: false, hazards: false, blinkTimer: 0, blinkOn: false,
      integrity: 1.0, offRoad: false
    },
    race: { lap: 1, totalLaps: 3, nextCp: 1, lapTime: 0, bestTime: 0, totalTime: 0, driftTarget: 2500, countdown: 0 },
    activeMission: null,
    missionTimeLeft: 0,
    missionTargetIdx: 0,
    missionStartDrift: 0,
    parkHoldTimer: 0,
    lastReward: null
  };

  function saveCareer() {
    sim.hasExistingSave = true;
    try {
      localStorage.setItem('apex_horizon_save_v3', JSON.stringify({
        credits: sim.credits, xp: sim.xp, level: sim.level, wins: sim.wins, missionsDone: sim.missionsDone,
        selectedId: sim.selectedId,
        owned: CATALOG.filter(c => c.owned).map(c => c.id),
        completedMissions: sim.completedMissions,
        completedRaces: sim.completedRaces,
        ownedGarages: sim.ownedGarages,
        unlockedAchievements: sim.unlockedAchievements,
        escapedCops: sim.escapedCops,
        profiles
      }));
    } catch (_) {}
  }
  function loadCareer() {
    try {
      const raw = localStorage.getItem('apex_horizon_save_v3') || localStorage.getItem('apex_horizon_save_v2');
      if (!raw) return;
      sim.hasExistingSave = true;
      const d = JSON.parse(raw);
      if (typeof d.credits === 'number') sim.credits = d.credits;
      if (typeof d.xp === 'number') sim.xp = d.xp;
      if (typeof d.level === 'number') sim.level = d.level;
      if (typeof d.wins === 'number') sim.wins = d.wins;
      if (typeof d.missionsDone === 'number') sim.missionsDone = d.missionsDone;
      if (typeof d.escapedCops === 'number') sim.escapedCops = d.escapedCops;
      if (d.selectedId && CATALOG.some(c => c.id === d.selectedId)) sim.selectedId = d.selectedId;
      if (Array.isArray(d.completedMissions)) sim.completedMissions = d.completedMissions;
      if (Array.isArray(d.completedRaces)) sim.completedRaces = d.completedRaces;
      if (Array.isArray(d.ownedGarages)) {
        sim.ownedGarages = d.ownedGarages;
        GARAGES.forEach(g => { if (d.ownedGarages.includes(g.id)) g.owned = true; });
      }
      if (Array.isArray(d.unlockedAchievements)) sim.unlockedAchievements = d.unlockedAchievements;
      if (Array.isArray(d.owned)) CATALOG.forEach(c => { if (d.owned.includes(c.id)) c.owned = true; });
      if (d.profiles) Object.keys(d.profiles).forEach(k => { if (profiles[k]) Object.assign(profiles[k], d.profiles[k]); });
    } catch (_) {}
  }
  function resetCareerProgress(startFreshMissionMode) {
    sim.credits = 1250000; sim.xp = 0; sim.level = 1; sim.wins = 0; sim.missionsDone = 0;
    sim.escapedCops = 0; sim.completedMissions = []; sim.completedRaces = []; sim.unlockedAchievements = [];
    sim.ownedGarages = ['gar_sp']; GARAGES.forEach(g => { g.owned = (g.id === 'gar_sp'); });
    const starters = new Set(['lambo_huracan_sto', 'chevy_corvette_z06', 'nissan_gtr_nismo', 'chevy_camaro_zl1', 'nissan_silvia_s15', 'mercedes_s63_amg', 'mercedes_g63_amg']);
    CATALOG.forEach(c => { c.owned = starters.has(c.id) || AUTO_OWNED_KAGGLE.has(c.id) || c.price <= 65000; });
    sim.selectedId = 'lambo_huracan_sto';
    sim.activeMission = null; sim.wantedStars = 0; sim.wantedState = 'NONE';
    sim.meshVersion += 1;
    try { localStorage.removeItem('apex_horizon_save_v3'); localStorage.removeItem('apex_horizon_save_v2'); } catch (_) {}
    if (startFreshMissionMode) sim.menuActive = false;
    resetTrackCar();
  }
  loadCareer();

  function awardMatchReward(title, creditsEarned, xpEarned, breakdown) {
    sim.credits += creditsEarned;
    sim.xp += xpEarned;
    while (sim.xp >= sim.level * 500) {
      sim.xp -= sim.level * 500;
      sim.level += 1;
    }
    sim.lastReward = { id: Date.now(), title, credits: creditsEarned, xp: xpEarned, breakdown };
    saveCareer();
  }

  function getActiveRoute() {
    return RACE_ROUTES[sim.raceMode] || RACE_ROUTES.circuit;
  }

  function resetTrackCar(spawnPos, yawOverride) {
    const route = getActiveRoute();
    const p0 = spawnPos || route[0];
    const p1 = route[1] || [p0[0] + 50, p0[1], 0];
    const yaw = typeof yawOverride === 'number' ? yawOverride : (spawnPos ? 0 : Math.atan2(p1[1] - p0[1], p1[0] - p0[0]) * RAD);
    Object.assign(sim.car, {
      pos: [p0[0], p0[1], 0.04], yawDeg: yaw, pitchDeg: 0, rollDeg: 0, vx: 0, vy: 0, yawRate: 0,
      speedMs: 0, rpm: 950, gear: 1, turboBar: 0, nitro: 1.0, nitroActive: false,
      driftAngle: 0, drifting: false, driftScore: 0, steerSmoothed: 0, integrity: 1.0, offRoad: false
    });
    sim.race = {
      lap: 1, totalLaps: (sim.raceMode === 'sprint' || sim.raceMode === 'drag') ? 1 : 3, nextCp: 1 % route.length,
      lapTime: 0, bestTime: 0, totalTime: 0, driftTarget: 2500,
      countdown: (!sim.activeMission && sim.raceMode !== 'freeroam') ? 3.2 : 0
    };
    aiRivals.forEach((ai, idx) => {
      ai.wpIdx = 1 % route.length; ai.lap = 1;
      ai.pos = [p0[0] - (idx + 1) * 8 * Math.cos(yaw * DEG), p0[1] - (idx + 1) * 8 * Math.sin(yaw * DEG), 0.04];
      ai.yawDeg = yaw;
    });
    sim.camPos = [p0[0] - Math.cos(yaw * DEG) * 5.6, p0[1] - Math.sin(yaw * DEG) * 5.6, 2.0];
  }

  function getLiveStandings() {
    const route = getActiveRoute();
    const score = (lap, nextCp, pos) => {
      const cp = route[nextCp % route.length];
      const d = Math.hypot(cp[0] - pos[0], cp[1] - pos[1]);
      return lap * 100000 + ((nextCp === 0 ? route.length : nextCp) * 1000) - d;
    };
    const rows = [{ isPlayer: true, name: 'You', spd: sim.car.speedMs * 3.6, sc: score(sim.race.lap, sim.race.nextCp, sim.car.pos) }];
    aiRivals.forEach(ai => rows.push({ isPlayer: false, name: ai.name, spd: ai.speedMs * 3.6, sc: score(ai.lap, ai.wpIdx, ai.pos) }));
    rows.sort((a, b) => b.sc - a.sc);
    const rank = rows.findIndex(r => r.isPlayer) + 1;
    const suf = rank === 1 ? 'st' : (rank === 2 ? 'nd' : (rank === 3 ? 'rd' : 'th'));
    return { rank, posText: `${rank}${suf} / ${rows.length}`, rows };
  }

  function preventCameraCollision(carPos, camPos) {
    let out = [camPos[0], camPos[1], Math.max(0.42, camPos[2])];
    for (const b of BUILDING_COLLIDERS) {
      const hw = b.w * 0.5 + 0.9, hd = b.d * 0.5 + 0.9;
      if (out[2] < b.h && Math.abs(out[0] - b.cx) < hw && Math.abs(out[1] - b.cy) < hd) {
        out[0] = carPos[0] + (out[0] - carPos[0]) * 0.45;
        out[1] = carPos[1] + (out[1] - carPos[1]) * 0.45;
        out[2] = Math.max(out[2], 1.45);
      }
    }
    return out;
  }
  resetTrackCar();

  function distPointToSeg(px, py, ax, ay, bx, by) {
    const dx = bx - ax, dy = by - ay;
    const len2 = dx * dx + dy * dy;
    if (len2 < 0.001) return Math.hypot(px - ax, py - ay);
    const t = clamp(((px - ax) * dx + (py - ay) * dy) / len2, 0, 1);
    return Math.hypot(px - (ax + t * dx), py - (ay + t * dy));
  }

  function isPointOnCityRoad(x, y) {
    for (const s of CITY_STREETS) {
      if (s.axis === 'x' && Math.abs(y - s.coord) <= s.halfWidth && x >= s.min && x <= s.max) return true;
      if (s.axis === 'y' && Math.abs(x - s.coord) <= s.halfWidth && y >= s.min && y <= s.max) return true;
    }
    for (const hw of HIGHWAY_SEGMENTS) {
      for (let i = 0; i + 1 < hw.pts.length; i++) {
        if (distPointToSeg(x, y, hw.pts[i][0], hw.pts[i][1], hw.pts[i+1][0], hw.pts[i+1][1]) <= hw.halfWidth) return true;
      }
    }
    return false;
  }

  function getNearestPetrolBunk(x, y) {
    let best = PETROL_BUNKS[0], bestD = 1e9;
    for (const pb of PETROL_BUNKS) {
      const d = Math.hypot(x - pb.pos[0], y - pb.pos[1]);
      if (d < bestD) { bestD = d; best = pb; }
    }
    return { bunk: best, dist: bestD };
  }

  function getStats(id) {
    const c = CATALOG.find(x => x.id === id) || CATALOG[0];
    const p = profiles[c.id];
    const engMul = 1 + p.engStage * 0.10 + (p.turboStage > 0 ? 0.08 * p.turboStage : 0);
    const aeroTopPenalty = p.spoiler * 3 + p.bodyKit * 2;
    const hp = c.hp * engMul;
    const torque = c.torque * engMul;
    const topSpeed = (c.topSpeed + p.engStage * 12 + p.turboStage * 14 - aeroTopPenalty) / (p.finalDrive * 0.35 + 0.65);
    const zeroTo100 = clamp(c.zeroTo100 / Math.sqrt(engMul) / Math.sqrt(p.finalDrive), 1.65, 8.5);
    const handling = clamp(72 + (c.grip - 1.1) * 65 + p.spoiler * 3.5 + p.bodyKit * 2.5 + p.suspStage * 2.5 + (p.tire === 3 ? 8 : 0), 30, 99);
    const braking = clamp(68 + p.brakeStage * 7 + (c.grip - 1.1) * 35, 35, 99);
    const weight = c.weight - (p.bodyKit === 3 ? 45 : 0) - (p.exhaust >= 2 ? 12 : 0);
    const hpPerTon = Math.round(hp / (weight / 1000));
    const pi = Math.round(hpPerTon * 0.44 + topSpeed * 0.78 + (10 - zeroTo100) * 32 + c.grip * 115 + p.engStage * 22 + p.turboStage * 20);
    const tier = pi >= 960 ? 'S+' : (pi >= 840 ? 'S' : (pi >= 740 ? 'A' : 'B'));
    return { hp, torque, weight, topSpeed, zeroTo100, handling, braking, pi, hpPerTon, tier, rank: c.rank, manufacturer: c.manufacturer };
  }

  function stepSim(dt) {
    sim.worldTime += dt;
    sim.signalPhase = (Math.floor(sim.worldTime / 8.0) % 2 === 0) ? 'EW' : 'NS';
    if (sim.dialogueTimer > 0) {
      sim.dialogueTimer = Math.max(0, sim.dialogueTimer - dt);
      if (sim.dialogueTimer <= 0) sim.dialogueBanner = null;
    }

    const sr = sim.showroom;
    if (sr.autoRotate && !sr.interior) sr.turntableYaw = (sr.turntableYaw + 14 * dt) % 360;
    sr.interiorAlpha = clamp(sr.interiorAlpha + (sr.interior ? 1 : -1) * dt * 2.4, 0, 1);

    // Cinematic Live 3D Orbit Camera when Main Menu overlay is open
    if (sim.screen === 'drive' && sim.menuActive) {
      const t = sim.worldTime * 0.25;
      sim.camPos = [sim.car.pos[0] + Math.cos(t) * 7.2, sim.car.pos[1] + Math.sin(t) * 7.2, 1.85];
      const dir = [sim.car.pos[0] - sim.camPos[0], sim.car.pos[1] - sim.camPos[1], 0.65 - sim.camPos[2]];
      sim.camRot = quatFromYawPitchRoll(Math.atan2(dir[2], Math.hypot(dir[0], dir[1])) * RAD, Math.atan2(dir[1], dir[0]) * RAD, 0);
      sim.camFov = 58;
    }

    if (sim.screen !== 'drive') return;

    const c = CATALOG.find(x => x.id === sim.selectedId) || CATALOG[0];
    const p = profiles[c.id];
    const stats = getStats(c.id);
    const wInfo = WEATHER_PRESETS[sim.weather] || WEATHER_PRESETS.Clear;

    const thr = clamp(sim.input.throttle, 0, 1);
    const brk = clamp(sim.input.brake, 0, 1);
    const rawSteer = clamp(sim.input.steer, -1, 1);
    const hb = !!sim.input.handbrake;
    const ctrl = sim.controls;
    sim.car.hornActive = !!sim.input.horn && !sim.onFoot;
    sim.car.crashImpulse = Math.max(0, sim.car.crashImpulse - dt * 3.5);

    // Third-Person On-Foot Exploration & World Interaction Prompts
    if (sim.onFoot) {
      const sprint = !!sim.input.nitro;
      const moveFwd = thr - brk;
      const turn = rawSteer;
      sim.playerChar.yawDeg = normAngle(sim.playerChar.yawDeg - turn * 155 * dt);
      const spdWalk = sprint ? 8.2 : 4.2;
      if (Math.abs(moveFwd) > 0.08) {
        const yRad = sim.playerChar.yawDeg * DEG;
        sim.playerChar.pos[0] = clamp(sim.playerChar.pos[0] + Math.cos(yRad) * moveFwd * spdWalk * dt, -CITY_LIMIT, CITY_LIMIT);
        sim.playerChar.pos[1] = clamp(sim.playerChar.pos[1] + Math.sin(yRad) * moveFwd * spdWalk * dt, -CITY_LIMIT, CITY_LIMIT);
        sim.playerChar.walkPhase += dt * (sprint ? 14 : 8.5);
        sim.playerChar.sprinting = sprint;
      }
      const pRad = (sim.playerChar.yawDeg + sim.lookYaw) * DEG;
      const idealCam = [sim.playerChar.pos[0] - Math.cos(pRad) * 3.8, sim.playerChar.pos[1] - Math.sin(pRad) * 3.8, 1.95];
      sim.camPos = sim.camPos.map((v, i) => lerp(v, idealCam[i], clamp(dt * 12, 0, 1)));
      const dirCam = [sim.playerChar.pos[0] - sim.camPos[0], sim.playerChar.pos[1] - sim.camPos[1], 1.15 - sim.camPos[2]];
      sim.camRot = quatFromYawPitchRoll(Math.atan2(dirCam[2], Math.hypot(dirCam[0], dirCam[1])) * RAD, Math.atan2(dirCam[1], dirCam[0]) * RAD, 0);
      sim.camFov = lerp(sim.camFov, 66, dt * 8);
    }

    // Check contextual [F] interaction target (Dealership, Garage, Vehicle, NPC Contact)
    const actorPos = sim.onFoot ? sim.playerChar.pos : sim.car.pos;
    sim.interactPrompt = null;
    // Service Centres repair & tune smoothly on drive-in; Dealerships/Garages prompt [F]
    for (const sc of SERVICE_CENTRES) {
      if (Math.hypot(actorPos[0] - sc.pos[0], actorPos[1] - sc.pos[1]) < 13) {
        if (sim.car.integrity < 0.99) sim.car.integrity = Math.min(1.0, sim.car.integrity + 0.25 * dt);
        if (!sim.interactPrompt) sim.interactPrompt = `[F] Service & Upgrade at ${sc.name}`;
        break;
      }
    }
    for (const d of DEALERSHIPS) {
      if (Math.hypot(actorPos[0] - d.pos[0], actorPos[1] - d.pos[1]) < 15) {
        sim.interactPrompt = `[F] Browse ${d.name}`;
        break;
      }
    }
    if (!sim.interactPrompt) {
      for (const g of GARAGES) {
        if (Math.hypot(actorPos[0] - g.pos[0], actorPos[1] - g.pos[1]) < 15) {
          sim.interactPrompt = g.owned ? `[F] Enter ${g.name}` : `[F] Buy ${g.name} ($${g.price.toLocaleString()})`;
          break;
        }
      }
    }
    if (!sim.interactPrompt && sim.onFoot) {
      const dc = Math.hypot(actorPos[0] - sim.car.pos[0], actorPos[1] - sim.car.pos[1]);
      if (dc < 6.0) sim.interactPrompt = `[F] Enter ${c.name}`;
      else {
        for (const pk of parkedCars) {
          if (Math.hypot(actorPos[0] - pk.pos[0], actorPos[1] - pk.pos[1]) < 5.5) {
            sim.interactPrompt = `[F] Commandeer Parked Car`;
            break;
          }
        }
      }
    } else if (!sim.interactPrompt && !sim.onFoot && sim.car.speedMs < 6.5) {
      sim.interactPrompt = `[F] Step Out On Foot`;
    }

    // Petrol / Fuel Consumption & Auto-Refuel at any Petrol Bunk
    const nearPB = getNearestPetrolBunk(sim.car.pos[0], sim.car.pos[1]);
    sim.car.refueling = false;
    if (nearPB.dist < 16.5 && sim.car.speedMs < 7.5 && sim.car.fuel < 0.995) {
      sim.car.refueling = true;
      const added = Math.min(1.0 - sim.car.fuel, 0.28 * dt);
      sim.car.fuel = Math.min(1.0, sim.car.fuel + added);
      sim.credits = Math.max(0, sim.credits - Math.round(added * 220));
    } else if (thr > 0.05 && sim.car.fuel > 0) {
      const burnRate = (0.0014 + 0.0022 * thr + (sim.car.nitroActive ? 0.0026 : 0)) * (c.hp / 600);
      sim.car.fuel = Math.max(0, sim.car.fuel - burnRate * dt);
    }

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

    // Update current nearest city name naturally as player drives across Brazil
    if (sim.raceMode === 'freeroam' && !sim.activeMission) {
      for (const hub of WORLD_CITIES) {
        if (Math.hypot(sim.car.pos[0] - hub.center[0], sim.car.pos[1] - hub.center[1]) < hub.gridR + 90) {
          sim.activeCityName = hub.name;
          break;
        }
      }
    }

    // Tuned Lower Steering Sensitivity + Curve Linearity + Speed-Sensitive Damping
    const shapedSteer = Math.sign(rawSteer) * Math.pow(Math.abs(rawSteer), ctrl.steerLinearity || 1.85) * (ctrl.steerSensitivity || 0.55);
    const speedNorm = clamp(speed / 82, 0, 1);
    const speedSteerClamp = lerp(1.0, 0.16, Math.pow(speedNorm, 0.80));
    const targetSteer = clamp(shapedSteer * speedSteerClamp, -1, 1);
    const steerRate = Math.abs(targetSteer) > 0.03 ? 3.8 : 7.5;
    sim.car.steerSmoothed = moveTowards(sim.car.steerSmoothed, targetSteer, steerRate * dt);

    const hasFuel = sim.car.fuel > 0.002;
    const canNitro = hasFuel && sim.input.nitro && sim.car.nitro > 0.02 && thr > 0.1;
    sim.car.nitroActive = canNitro;
    if (canNitro) sim.car.nitro = Math.max(0, sim.car.nitro - 0.22 * dt);
    else sim.car.nitro = Math.min(1.0, sim.car.nitro + (sim.car.drifting ? 0.07 : 0.04) * dt);

    const onRoad = isPointOnCityRoad(sim.car.pos[0], sim.car.pos[1]);
    sim.car.offRoad = !onRoad;
    const offRoadMul = onRoad ? 1.0 : (c.offRoadMult || (c.class === 'SUV' || c.class === 'Off-Road' || c.class === 'Pickup Truck' ? 1.38 : 0.85));
    const surfaceGrip = (onRoad ? wInfo.grip : wInfo.grip * 0.72) * offRoadMul;

    // Hydraulic + ABS Brakes with smooth stop-hold before reverse
    const maxSpeedMs = stats.topSpeed / 3.6;
    const accelForce = hasFuel ? (stats.hp * 745.7) / Math.max(9, speed + 9) / c.weight : 0;
    let ax = 0;
    sim.car.brakePressure = clamp(brk + (hb ? 0.85 : 0), 0, 1);
    const countdownActive = !sim.activeMission && sim.raceMode !== 'freeroam' && sim.race.countdown > 0;
    if (countdownActive) sim.race.countdown = Math.max(0, sim.race.countdown - dt);

    if (!sim.onFoot && !countdownActive) {
      if (thr > 0.05 && hasFuel) {
        ax += clamp(accelForce * thr * (canNitro ? 1.38 : 1.0) * (0.60 + 0.40 * surfaceGrip), 0, 18.5) * (1 - clamp(speed / maxSpeedMs, 0, 0.98));
      }
      if (brk > 0.05) {
        const bPow = (ctrl.brakePower || 1.22);
        if (vFwd > 0.8) {
          ax -= brk * (16.5 + p.brakeStage * 1.8) * bPow * surfaceGrip;
          sim.car.stopHoldTimer = 0.35;
        } else if (vFwd > -0.35 && sim.car.stopHoldTimer > 0) {
          vFwd = 0;
          sim.car.stopHoldTimer -= dt;
        } else {
          ax -= brk * 7.2;
        }
      } else {
        sim.car.stopHoldTimer = 0;
      }
      if (hb && speed > 0.4) ax -= 10.5 * (vFwd >= 0 ? 1 : -1);
    }
    ax -= vFwd * (onRoad ? 0.032 : (c.offRoadMult ? 0.055 : 0.12) + 0.00055 * speed);
    vFwd = clamp(vFwd + ax * dt, -20, maxSpeedMs);

    const steerAngleRad = sim.onFoot ? 0 : sim.car.steerSmoothed * c.maxSteerDeg * DEG;
    const targetYawRate = (speed > 0.5) ? (vFwd / c.wheelbase) * Math.tan(steerAngleRad) * (hb ? 1.32 : 0.78) : 0;
    const tireGripScale = (p.tire === 4 ? 0.72 : (p.tire === 3 ? 1.25 : 1.0)) * (c.grip / 1.20) * surfaceGrip;
    sim.car.yawRate = lerp(sim.car.yawRate, targetYawRate, clamp(dt * (hb ? 9.0 : 12.0), 0, 1));
    sim.car.yawDeg = normAngle(sim.car.yawDeg + sim.car.yawRate * RAD * dt);

    // High-speed Stability Assist reduces unwanted over-drifting unless Handbrake is active
    const slipBuild = hb ? 0.42 : (p.tire === 4 ? 0.15 : (ctrl.stabilityAssist ? 0.025 : 0.06));
    vLat += (-vFwd * sim.car.yawRate * slipBuild) * dt;
    const latDamp = hb ? 2.6 : ((ctrl.stabilityAssist ? 16.5 : 10.5) * tireGripScale * (sim.tcsOn ? 1.15 : 0.95));
    vLat *= Math.exp(-dt * latDamp);

    const nYaw = sim.car.yawDeg * DEG;
    sim.car.vx = vFwd * Math.cos(nYaw) - vLat * Math.sin(nYaw);
    sim.car.vy = vFwd * Math.sin(nYaw) + vLat * Math.cos(nYaw);
    sim.car.pos[0] = clamp(sim.car.pos[0] + sim.car.vx * dt, -CITY_LIMIT, CITY_LIMIT);
    sim.car.pos[1] = clamp(sim.car.pos[1] + sim.car.vy * dt, -CITY_LIMIT, CITY_LIMIT);

    // Real Z-Physics & Stunt Ramp Launches
    let floorZ = 0.04;
    for (const rmp of STUNT_RAMPS) {
      const rRad = rmp.yawDeg * DEG;
      const dx = sim.car.pos[0] - rmp.pos[0], dy = sim.car.pos[1] - rmp.pos[1];
      const lx = dx * Math.cos(rRad) + dy * Math.sin(rRad);
      const ly = -dx * Math.sin(rRad) + dy * Math.cos(rRad);
      if (Math.abs(lx) <= rmp.len * 0.5 && Math.abs(ly) <= rmp.halfW) {
        const slopeFrac = clamp((lx + rmp.len * 0.5) / rmp.len, 0, 1);
        floorZ = Math.max(floorZ, 0.04 + slopeFrac * rmp.height);
        if (speed > 14 && sim.car.pos[2] <= floorZ + 0.2) {
          sim.car.vz = Math.max(sim.car.vz, speed * (rmp.height / rmp.len) * 1.35);
        }
      }
    }
    sim.car.vz -= 21.0 * dt;
    sim.car.pos[2] += sim.car.vz * dt;
    if (sim.car.pos[2] <= floorZ) {
      if (sim.car.vz < -5.5) {
        sim.car.crashImpulse = clamp(-sim.car.vz / 18, 0.15, 0.9);
      }
      sim.car.pos[2] = floorZ;
      sim.car.vz = 0;
      sim.car.airTime = 0;
    } else {
      sim.car.airTime += dt;
      sim.car.maxJumpZ = Math.max(sim.car.maxJumpZ, sim.car.pos[2]);
    }

    // Building Collider AABB Physics & Realistic Damage
    for (const b of BUILDING_COLLIDERS) {
      const hwB = b.w * 0.5 + 1.1, hdB = b.d * 0.5 + 1.1;
      const dx = sim.car.pos[0] - b.cx, dy = sim.car.pos[1] - b.cy;
      if (Math.abs(dx) < hwB && Math.abs(dy) < hdB) {
        const penX = hwB - Math.abs(dx), penY = hdB - Math.abs(dy);
        if (penX < penY) {
          sim.car.pos[0] += dx >= 0 ? penX : -penX;
          sim.car.vx *= -0.35;
        } else {
          sim.car.pos[1] += dy >= 0 ? penY : -penY;
          sim.car.vy *= -0.35;
        }
        if (speed > 6) {
          sim.car.integrity = Math.max(0.15, sim.car.integrity - clamp(speed * 0.004, 0.02, 0.14));
          sim.car.crashImpulse = clamp(speed / 35, 0.2, 1.0);
        }
      }
    }

    sim.car.pitchDeg = lerp(sim.car.pitchDeg, clamp(-ax * 0.20 + (sim.car.pos[2] > 0.2 ? clamp(sim.car.vz * 1.4, -14, 14) : 0), -15, 15), dt * 10);
    sim.car.rollDeg = lerp(sim.car.rollDeg, clamp(vFwd * sim.car.yawRate * 0.22, -4.5, 4.5), dt * 10);
    sim.car.driftAngle = speed > 3 ? Math.atan2(vLat, Math.abs(vFwd) + 0.5) * RAD : 0;
    sim.car.drifting = Math.abs(sim.car.driftAngle) > 12.0 && speed > 8.5;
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

    // Clear GPS if reached
    if (sim.gpsTarget && Math.hypot(sim.car.pos[0] - sim.gpsTarget[0], sim.car.pos[1] - sim.gpsTarget[1]) < 18) {
      sim.gpsTarget = null;
    }

    // Active Mission Logic (All 22 Story / Challenge / Stunt / Parking / Police Escape Missions)
    if (sim.activeMission) {
      const m = sim.activeMission;
      sim.missionTimeLeft = Math.max(0, sim.missionTimeLeft - dt);
      const curTarget = m.targets[sim.missionTargetIdx];
      const chkPos = sim.onFoot ? sim.playerChar.pos : sim.car.pos;
      const distT = curTarget ? Math.hypot(chkPos[0] - curTarget[0], chkPos[1] - curTarget[1]) : 999;

      const completeMission = (extraLine) => {
        const timeBonus = Math.round(sim.missionTimeLeft * 200);
        if (!sim.completedMissions.includes(m.id)) sim.completedMissions.push(m.id);
        if (m.unlockCarId) {
          const uc = CATALOG.find(x => x.id === m.unlockCarId);
          if (uc) uc.owned = true;
        }
        sim.missionsDone += 1; sim.wantedStars = 0; sim.wantedState = 'NONE';
        awardMatchReward(`MISSION PASSED: ${m.title}`, m.rewardCredits + timeBonus, m.rewardXp, extraLine || `Payout $${m.rewardCredits.toLocaleString()} + Bonus $${timeBonus.toLocaleString()}`);
        sim.activeMission = null;
      };

      if (m.escapeRequired) {
        if (sim.wantedStars === 0) completeMission('Police lost! Evaded 5-Star National Manhunt.');
      } else if (m.targetDriftScore) {
        if (distT <= 26) sim.missionTargetIdx = Math.min(m.targets.length - 1, sim.missionTargetIdx + 1);
        if ((sim.car.driftScore - sim.missionStartDrift) >= m.targetDriftScore) {
          completeMission(`Drift Target Cleared: ${Math.round(sim.car.driftScore - sim.missionStartDrift)} pts`);
        }
      } else if (m.targetJumpZ) {
        if (distT <= 22 && sim.car.pos[2] >= m.targetJumpZ) {
          completeMission(`Stunt Ramp Cleared (${sim.car.pos[2].toFixed(1)}m height)!`);
        }
      } else if (m.parkHoldGoal) {
        if (distT <= 14 && speed * 3.6 <= 3.0) {
          sim.parkHoldTimer += dt;
          if (sim.parkHoldTimer >= m.parkHoldGoal) {
            if (m.minIntegrity && sim.car.integrity < m.minIntegrity) {
              awardMatchReward('MISSION FAILED', 0, 40, 'Vehicle damaged before parking bay');
              sim.activeMission = null;
            } else {
              completeMission('Clean Valet Parking Verified!');
            }
          }
        } else {
          sim.parkHoldTimer = 0;
        }
      } else if (m.targetSpeedKmh) {
        if (distT <= 24 && (sim.missionTargetIdx < m.targets.length - 1 || speed * 3.6 >= m.targetSpeedKmh)) {
          sim.missionTargetIdx += 1;
          if (sim.missionTargetIdx >= m.targets.length) completeMission(`Outlaw Top Speed Run Cleared (${Math.round(speed * 3.6)} km/h)!`);
        }
      } else if (distT <= 22) {
        if (m.stealCarId && sim.missionTargetIdx === 0 && sim.selectedId !== m.stealCarId) {
          const bossCar = CATALOG.find(x => x.id === m.stealCarId);
          if (bossCar) { bossCar.owned = true; sim.selectedId = m.stealCarId; sim.meshVersion++; }
        }
        sim.missionTargetIdx += 1;
        if (sim.missionTargetIdx >= m.targets.length) {
          if (m.minIntegrity && sim.car.integrity < m.minIntegrity) {
            awardMatchReward('MISSION FAILED', 0, 50, 'Vehicle damaged below required integrity');
            sim.activeMission = null;
          } else {
            completeMission();
          }
        }
      }

      if (sim.activeMission && sim.missionTimeLeft <= 0) {
        awardMatchReward('MISSION FAILED', 0, 40, 'Time expired — try a faster build or nitro!');
        sim.activeMission = null;
      }
    }

    // Race Mode Checkpoint & Position-Scaled Match Completion Rewards
    const route = getActiveRoute();
    const raceCountingDown = !sim.activeMission && sim.raceMode !== 'freeroam' && sim.race.countdown > 0;
    if (!raceCountingDown) {
      sim.race.lapTime += dt;
      sim.race.totalTime += dt;
    }
    const cp = route[sim.race.nextCp % route.length];
    if (!sim.activeMission && !raceCountingDown && sim.raceMode !== 'freeroam' && Math.hypot(sim.car.pos[0] - cp[0], sim.car.pos[1] - cp[1]) <= 18.5) {
      if (sim.race.nextCp === 0) {
        if (sim.race.bestTime === 0 || sim.race.lapTime < sim.race.bestTime) sim.race.bestTime = sim.race.lapTime;
        sim.race.lapTime = 0;
        if (sim.race.lap >= sim.race.totalLaps) {
          const st = getLiveStandings();
          const posMult = st.rank === 1 ? 1.0 : (st.rank === 2 ? 0.65 : (st.rank === 3 ? 0.40 : 0.25));
          const basePrize = Math.round((sim.raceMode === 'circuit' ? 50000 : (sim.raceMode === 'sprint' ? 35000 : (sim.raceMode === 'drag' ? 28000 : 30000))) * posMult);
          const driftBonus = Math.round(sim.car.driftScore * 3);
          const cleanBonus = sim.car.integrity > 0.9 ? 8000 : 0;
          if (st.rank === 1) sim.wins += 1;
          if (!sim.completedRaces.includes(sim.raceMode)) sim.completedRaces.push(sim.raceMode);
          awardMatchReward(`${st.posText.split(' ')[0]} PLACE — ${sim.raceMode.toUpperCase()}!`, basePrize + driftBonus + cleanBonus, st.rank === 1 ? 500 : 280, `Prize $${basePrize.toLocaleString()} + Clean $${cleanBonus.toLocaleString()} + Drift $${driftBonus.toLocaleString()}`);
          sim.race.lap = 1;
        } else {
          sim.race.lap += 1;
        }
      } else if ((sim.raceMode === 'sprint' || sim.raceMode === 'drag') && sim.race.nextCp === route.length - 1) {
        const st = getLiveStandings();
        const basePrize = Math.round((sim.raceMode === 'drag' ? 28000 : 35000) * (st.rank === 1 ? 1.0 : 0.55));
        if (st.rank === 1) sim.wins += 1;
        if (!sim.completedRaces.includes(sim.raceMode)) sim.completedRaces.push(sim.raceMode);
        awardMatchReward(`${st.posText.split(' ')[0]} PLACE — ${sim.raceMode.toUpperCase()} FINISH!`, basePrize, 380, `Time ${fmtTime(sim.race.totalTime)} · Prize $${basePrize.toLocaleString()}`);
        resetTrackCar();
        return;
      }
      sim.race.nextCp = (sim.race.nextCp + 1) % route.length;
    }

    for (const ai of aiRivals) {
      if (raceCountingDown) continue;
      const tgt = route[ai.wpIdx % route.length];
      const adx = tgt[0] - ai.pos[0], ady = tgt[1] - ai.pos[1];
      if (Math.hypot(adx, ady) < 16) {
        ai.wpIdx = (ai.wpIdx + 1) % route.length;
        if (ai.wpIdx === 0) ai.lap = Math.min(3, ai.lap + 1);
      }
      const tyaw = Math.atan2(ady, adx) * RAD;
      ai.yawDeg = normAngle(ai.yawDeg + clamp(normAngle(tyaw - ai.yawDeg), -110 * dt, 110 * dt));
      const spd = ai.speedMs * (0.72 + 0.28 * wInfo.grip);
      ai.pos[0] += Math.cos(ai.yawDeg * DEG) * spd * dt;
      ai.pos[1] += Math.sin(ai.yawDeg * DEG) * spd * dt;
      ai.spin = (ai.spin + (spd / 0.35) * dt) % (2 * Math.PI);
    }

    // Update NPCs, GTA Wanted State Machine (PURSUIT -> SEARCHING -> ESCAPE), Police & Emergency Units
    const targetRef = sim.onFoot ? sim.playerChar.pos : sim.car.pos;
    if (speed * 3.6 > 245 && sim.wantedStars === 0) { sim.wantedStars = 1; sim.wantedTimer = 18; }
    let minPoliceDist = 9999;
    const activePoliceCount = sim.wantedStars >= 3 ? 3 : 2;
    for (let pi = 0; pi < policeCars.length; pi++) {
      const pc = policeCars[pi];
      if (sim.wantedStars > 0 && pi < activePoliceCount) {
        const dx = targetRef[0] - pc.pos[0], dy = targetRef[1] - pc.pos[1];
        const dist = Math.hypot(dx, dy);
        minPoliceDist = Math.min(minPoliceDist, dist);
        if (dist > 360) {
          pc.pos[0] = targetRef[0] - Math.cos(sim.car.yawDeg * DEG) * 165;
          pc.pos[1] = targetRef[1] - Math.sin(sim.car.yawDeg * DEG) * 165;
        } else {
          const ty = Math.atan2(dy, dx) * RAD;
          pc.yawDeg = normAngle(pc.yawDeg + clamp(normAngle(ty - pc.yawDeg), -125 * dt, 125 * dt));
          const pSpd = (pc.isSwat ? 23 : 26) + sim.wantedStars * 3.2;
          pc.pos[0] += Math.cos(pc.yawDeg * DEG) * pSpd * dt;
          pc.pos[1] += Math.sin(pc.yawDeg * DEG) * pSpd * dt;
          pc.spin = (pc.spin + (pSpd / 0.34) * dt) % (2 * Math.PI);
          if (!sim.onFoot && dist < 3.0 && speed > 4) {
            sim.car.integrity = Math.max(0.15, sim.car.integrity - 0.03);
            sim.wantedStars = Math.min(5, Math.max(sim.wantedStars, 2));
            sim.wantedTimer = 25;
          }
        }
      }
    }
    if (sim.wantedStars > 0) {
      if (minPoliceDist > 135) {
        sim.wantedState = 'SEARCHING';
        sim.wantedTimer = Math.max(0, sim.wantedTimer - dt * 1.45);
      } else {
        sim.wantedState = 'PURSUIT';
        sim.wantedTimer = Math.max(sim.wantedTimer, 12);
      }
      if (sim.wantedTimer <= 0) {
        sim.wantedStars = 0;
        sim.wantedState = 'NONE';
        sim.escapedCops += 1;
        sim.xp += 220;
        saveCareer();
      }
    } else {
      sim.wantedState = 'NONE';
    }

    // Airport Ground Support Vehicles patrol Guarulhos Apron
    for (const av of airportVehicles) {
      av.prog += av.dir * av.speedMs * dt;
      if (av.prog > av.maxP) av.dir = -1;
      if (av.prog < av.minP) av.dir = 1;
      av.pos[0] = av.prog;
      av.spin = (av.spin + (av.speedMs / 0.34) * dt) % (2 * Math.PI);
    }

    for (const npc of npcs) {
      const dn = Math.hypot(npc.pos[0] - targetRef[0], npc.pos[1] - targetRef[1]);
      if (npc.isCrosswalk) {
        const walkOk = sim.signalPhase === 'NS';
        if (walkOk && dn > 10) {
          npc.walkPhase += dt * 5.2;
          npc.pos[1] += npc.crossDir * npc.speed * dt;
          if (Math.abs(npc.pos[1] - npc.homeY) > 28) npc.crossDir *= -1;
          npc.yawDeg = npc.crossDir > 0 ? 90 : -90;
        }
      } else if (dn < 14 && speed > 10 && npc.role === 'citizen') {
        const away = Math.atan2(npc.pos[1] - targetRef[1], npc.pos[0] - targetRef[0]) * RAD;
        npc.yawDeg = away;
        npc.pos[0] += Math.cos(away * DEG) * 3.4 * dt;
        npc.pos[1] += Math.sin(away * DEG) * 3.4 * dt;
        npc.walkPhase += dt * 11;
      } else if (npc.speed > 0) {
        npc.walkPhase += dt * 4.5;
        npc.pos[0] += Math.cos(npc.yawDeg * DEG) * npc.speed * dt;
        npc.pos[1] += Math.sin(npc.yawDeg * DEG) * npc.speed * dt;
        if (Math.hypot(npc.pos[0] - npc.homeX, npc.pos[1] - npc.homeY) > 28) npc.yawDeg = normAngle(npc.yawDeg + 180);
      }
      if (dn < 1.9 && speed > 4 && !sim.onFoot) {
        sim.wantedStars = Math.min(5, sim.wantedStars + 1);
        sim.wantedTimer = 25;
      }
    }

    // Emergency Ambulances patrol major avenues
    for (const em of emergencyUnits) {
      em.prog += em.dir * em.speedMs * dt;
      if (em.prog > em.maxP) em.prog = em.minP;
      em.pos[0] = em.axis === 'x' ? em.prog : em.laneCoord + 4.5;
      em.pos[1] = em.axis === 'x' ? em.laneCoord - 4.5 : em.prog;
      em.spin = (em.spin + (em.speedMs / 0.36) * dt) % (2 * Math.PI);
    }

    // Intelligent AI Traffic: Signal Stopping, Night Density & Lane-Change Overtaking
    const isNightTraffic = sim.timeOfDay >= 20 || sim.timeOfDay <= 5.5;
    for (let ti = 0; ti < trafficCars.length; ti++) {
      if (isNightTraffic && ti % 2 === 1) continue;
      const tc = trafficCars[ti];
      const distToPlayer = Math.hypot(tc.pos[0] - sim.car.pos[0], tc.pos[1] - sim.car.pos[1]);
      // Stop for red traffic signal right before intersection crosswalks (spacing 160m)
      const modCoord = ((tc.prog % 160) + 160) % 160;
      const nearRed = ((tc.axis === 'x' && sim.signalPhase !== 'EW') || (tc.axis === 'y' && sim.signalPhase !== 'NS'))
        && ((tc.dir > 0 && modCoord > 136 && modCoord < 147) || (tc.dir < 0 && modCoord > 13 && modCoord < 24));
      tc.braking = nearRed || distToPlayer < 16.0;
      // Smooth lane change when overtaking a slow/stopped obstacle ahead
      const targetShift = (distToPlayer < 26 && !nearRed) ? tc.dir * 3.6 : 0;
      tc.laneShift = lerp(tc.laneShift || 0, targetShift, clamp(dt * 3.5, 0, 1));
      const curSpd = nearRed ? 0 : (distToPlayer < 12 ? tc.speedMs * 0.25 : tc.speedMs);
      tc.prog += tc.dir * curSpd * dt;
      if (tc.prog > tc.maxP) tc.prog = tc.minP;
      if (tc.prog < tc.minP) tc.prog = tc.maxP;
      tc.pos[0] = tc.axis === 'x' ? tc.prog : (tc.laneCoord + tc.laneOffset + tc.laneShift);
      tc.pos[1] = tc.axis === 'x' ? (tc.laneCoord - tc.laneOffset - tc.laneShift) : tc.prog;
      // If wrapping landed near player car, nudge cleanly ahead so traffic never spawns on player
      if (Math.hypot(tc.pos[0] - sim.car.pos[0], tc.pos[1] - sim.car.pos[1]) < 9.0 && curSpd > 0) {
        tc.prog += tc.dir * 26;
      }
      tc.spin = (tc.spin + (curSpd / 0.34) * dt) % (2 * Math.PI);

      if (!sim.onFoot && distToPlayer < 2.6) {
        const nx = (sim.car.pos[0] - tc.pos[0]) / Math.max(0.1, distToPlayer);
        const ny = (sim.car.pos[1] - tc.pos[1]) / Math.max(0.1, distToPlayer);
        sim.car.pos[0] += nx * (2.6 - distToPlayer);
        sim.car.pos[1] += ny * (2.6 - distToPlayer);
        sim.car.vx = sim.car.vx * 0.45 + nx * 8.0;
        sim.car.vy = sim.car.vy * 0.45 + ny * 8.0;
        sim.car.integrity = Math.max(0.15, sim.car.integrity - 0.04);
        sim.car.crashImpulse = Math.max(sim.car.crashImpulse, clamp(speed / 28, 0.25, 0.95));
      }
    }

    // Check Achievements dynamically
    const speedKmhNow = speed * 3.6;
    for (const ach of ACHIEVEMENTS_DEF) {
      if (!sim.unlockedAchievements.includes(ach.id) && ach.check(sim, speedKmhNow)) {
        sim.unlockedAchievements.push(ach.id);
        sim.xp += 150;
        sim.dialogueBanner = { contact: 'ACHIEVEMENT UNLOCKED', text: `${ach.title} — ${ach.desc} (+150 XP)` };
        sim.dialogueTimer = 5.0;
        saveCareer();
      }
    }

    const carQ = quatFromYawPitchRoll(sim.car.pitchDeg, sim.car.yawDeg, sim.car.rollDeg);
    if (!sim.onFoot && !sim.menuActive) {
      if (sim.camMode === 0 || sim.camMode === 1) {
        const isClose = sim.camMode === 1;
        const distBack = (isClose ? 3.85 : 5.65) + speedNorm * (isClose ? 0.65 : 1.05) + (canNitro ? 0.45 : 0);
        const camH = isClose ? 1.55 : 2.04;
        const lookYawRad = (sim.car.yawDeg + sim.lookYaw) * DEG;
        const ideal = [sim.car.pos[0] - Math.cos(lookYawRad) * distBack, sim.car.pos[1] - Math.sin(lookYawRad) * distBack, sim.car.pos[2] + camH];
        const smoothed = sim.camPos.map((v, idx) => lerp(v, ideal[idx], clamp(dt * 12, 0, 1)));
        sim.camPos = preventCameraCollision(sim.car.pos, smoothed);
        const dir = [sim.car.pos[0] - sim.camPos[0], sim.car.pos[1] - sim.camPos[1], sim.car.pos[2] + 0.88 - sim.camPos[2]];
        sim.camRot = quatFromYawPitchRoll(Math.atan2(dir[2], Math.hypot(dir[0], dir[1])) * RAD, Math.atan2(dir[1], dir[0]) * RAD, 0);
        sim.camFov = lerp(sim.camFov, (isClose ? 68 : 63) + speedNorm * 16 + (canNitro ? 7 : 0), dt * 10);
      } else if (sim.camMode === 2) {
        const off = quatRotate(carQ, [-0.18, -0.36, 0.94]);
        sim.camPos = [sim.car.pos[0] + off[0], sim.car.pos[1] + off[1], sim.car.pos[2] + off[2]];
        sim.camRot = quatFromYawPitchRoll(sim.car.pitchDeg + sim.lookPitch, sim.car.yawDeg + sim.lookYaw, sim.car.rollDeg);
        sim.camFov = 74 + speedNorm * 8;
      } else if (sim.camMode === 3) {
        const off = quatRotate(carQ, [0.45, 0, 1.06]);
        sim.camPos = [sim.car.pos[0] + off[0], sim.car.pos[1] + off[1], sim.car.pos[2] + off[2]];
        sim.camRot = carQ; sim.camFov = 72 + speedNorm * 12;
      } else if (sim.camMode === 4) {
        const off = quatRotate(carQ, [2.15, 0, 0.44]);
        sim.camPos = [sim.car.pos[0] + off[0], sim.car.pos[1] + off[1], sim.car.pos[2] + off[2]];
        sim.camRot = carQ; sim.camFov = 82 + speedNorm * 14;
      } else {
        const t = performance.now() * 0.0005;
        const orb = [sim.car.pos[0] + Math.cos(t) * 6.5, sim.car.pos[1] + Math.sin(t) * 6.5, sim.car.pos[2] + 1.75];
        sim.camPos = preventCameraCollision(sim.car.pos, orb);
        const dir = [sim.car.pos[0] - sim.camPos[0], sim.car.pos[1] - sim.camPos[1], sim.car.pos[2] + 0.65 - sim.camPos[2]];
        sim.camRot = quatFromYawPitchRoll(Math.atan2(dir[2], Math.hypot(dir[0], dir[1])) * RAD, Math.atan2(dir[1], dir[0]) * RAD, 0);
        sim.camFov = 56;
      }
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
      { met: 0.74, rough: 0.13 }, { met: 0.15, rough: 0.78 }, { met: 0.38, rough: 0.42 },
      { met: 0.80, rough: 0.14 }, { met: 0.96, rough: 0.06 }
    ][p.finish] || { met: 0.74, rough: 0.13 };

    const route = getActiveRoute();
    const mTarget = sim.activeMission ? sim.activeMission.targets[sim.missionTargetIdx] : null;
    const cp = mTarget || route[sim.race.nextCp % route.length];
    const targetPt = sim.gpsTarget || cp;
    const cpDist = Math.hypot(targetPt[0] - sim.car.pos[0], targetPt[1] - sim.car.pos[1]);
    const prog = clamp(((sim.race.lap - 1) * route.length + sim.race.nextCp) / (sim.race.totalLaps * route.length), 0, 1);

    const aiList = aiRivals.map(ai => ({
      name: ai.name, car: ai.car, pos: ai.pos, rot: quatFromYawPitchRoll(0, ai.yawDeg, 0),
      speedKmh: ai.speedMs * 3.6, lap: ai.lap, color: ai.color,
      wheels: [0, 1, 2, 3].map(() => ({ steer: 0, spin: ai.spin, susp: 0 }))
    }));

    const trafficList = trafficCars.map(tc => ({
      pos: tc.pos, rot: quatFromYawPitchRoll(0, tc.yawDeg, 0), color: tc.color, braking: tc.braking,
      wheels: [0, 1, 2, 3].map(() => ({ steer: 0, spin: tc.spin, susp: 0 }))
    }));

    const nearPBState = getNearestPetrolBunk(sim.car.pos[0], sim.car.pos[1]);

    return {
      screen: sim.screen, menuActive: sim.menuActive, raceMode: sim.raceMode, weather: sim.weather, weatherProps: wInfo,
      timeOfDay: sim.timeOfDay, signalPhase: sim.signalPhase, gpsTarget: sim.gpsTarget, meshVersion: sim.meshVersion,
      wantedStars: sim.wantedStars, wantedState: sim.wantedState,
      onFoot: sim.onFoot, playerChar: sim.playerChar, interactPrompt: sim.interactPrompt,
      dialogueBanner: sim.dialogueBanner,
      completedMissions: sim.completedMissions, completedRaces: sim.completedRaces, ownedGarages: sim.ownedGarages,
      unlockedAchievements: sim.unlockedAchievements, hasExistingSave: sim.hasExistingSave,
      raceCountdown: sim.race.countdown, standings: getLiveStandings().rows,
      controls: sim.controls,
      nearestBunkDist: Math.round(nearPBState.dist),
      nearestBunkPos: nearPBState.bunk.pos,
      profileCareer: { credits: sim.credits, xp: sim.xp, nextLevelXp: sim.level * 500, level: sim.level, wins: sim.wins, missionsDone: sim.missionsDone, garagesCount: sim.ownedGarages.length },
      mission: sim.activeMission ? {
        title: sim.activeMission.title, type: sim.activeMission.type, contact: sim.activeMission.contact || 'Dispatch', desc: sim.activeMission.desc,
        timeLeft: sim.missionTimeLeft, step: sim.missionTargetIdx + 1, totalSteps: sim.activeMission.targets.length,
        driftGained: Math.round(sim.car.driftScore - sim.missionStartDrift),
        driftGoal: sim.activeMission.targetDriftScore || 0,
        speedGoal: sim.activeMission.targetSpeedKmh || 0,
        parkHold: sim.parkHoldTimer
      } : null,
      lastReward: sim.lastReward,
      vehicle: {
        id: c.id, name: c.name, pos: sim.car.pos, rot: carQ,
        speedKmh, rpm: sim.car.rpm, redline: c.redline, gear: sim.car.gear,
        turboBar: sim.car.turboBar, nitro: sim.car.nitro, nitroActive: sim.car.nitroActive,
        fuel: sim.car.fuel, refueling: sim.car.refueling, brakePressure: sim.car.brakePressure, throttleInput: sim.input.throttle,
        driftAngle: sim.car.driftAngle, drifting: sim.car.drifting, driftScore: Math.round(sim.car.driftScore),
        steerWheelDeg: sim.car.steerSmoothed * 270, integrity: sim.car.integrity,
        offRoad: sim.car.offRoad, absOn: sim.absOn, tcsOn: sim.tcsOn,
        lighting: {
          headLow: sim.car.headLow || sim.timeOfDay >= 18.0 || sim.timeOfDay <= 6.5, headHigh: sim.car.headHigh,
          brake: sim.input.brake > 0.05 || sim.input.handbrake, reverse: sim.car.gear === -1,
          leftBlink: (sim.car.leftInd || sim.car.hazards) && sim.car.blinkOn,
          rightBlink: (sim.car.rightInd || sim.car.hazards) && sim.car.blinkOn
        },
        wheels: [0, 1, 2, 3].map(w => ({
          steer: w < 2 ? sim.car.steerSmoothed * c.maxSteerDeg : 0,
          spin: sim.car.wheelSpin[w], susp: 0, brakeGlow: sim.input.brake > 0.2 ? 0.7 : 0,
          smoke: (w >= 2 && (sim.car.drifting || sim.input.handbrake) && sim.car.speedMs > 5) ? 65 : 0,
          dust: (sim.car.offRoad && sim.car.speedMs > 4) ? 55 : 0,
          surface: sim.car.offRoad ? 3 : 0,
          abs: sim.absOn && sim.input.brake > 0.4 && sim.car.speedMs > 4,
          tcs: sim.tcsOn && sim.input.throttle > 0.8 && sim.car.speedMs < 12
        }))
      },
      remote: aiList[0], opponents: aiList, traffic: trafficList,
      parked: parkedCars.map(pk => ({ pos: pk.pos, rot: quatFromYawPitchRoll(0, pk.yawDeg, 0), color: pk.color, wheels: [0,1,2,3].map(()=>({steer:0,spin:0,susp:0})) })),
      emergency: emergencyUnits.map(em => ({ pos: em.pos, rot: quatFromYawPitchRoll(0, em.dir > 0 ? (em.axis==='x'?0:90) : (em.axis==='x'?180:-90), 0), wheels: [0,1,2,3].map(()=>({steer:0,spin:em.spin,susp:0})) })),
      airportVehicles: airportVehicles.map(av => ({ pos: av.pos, rot: quatFromYawPitchRoll(0, av.dir > 0 ? 0 : 180, 0), wheels: [0,1,2,3].map(()=>({steer:0,spin:av.spin,susp:0})) })),
      npcs: npcs.filter(n => {
        const refP = sim.onFoot ? sim.playerChar.pos : sim.car.pos;
        return Math.hypot(n.pos[0] - refP[0], n.pos[1] - refP[1]) < 240;
      }).map(n => ({
        pos: n.pos, yawDeg: n.yawDeg, walkPhase: n.walkPhase, role: n.role, shirt: n.shirt, pants: n.pants
      })),
      police: sim.wantedStars > 0 ? policeCars.slice(0, sim.wantedStars >= 3 ? 3 : 2).map(pc => ({
        pos: pc.pos, rot: quatFromYawPitchRoll(0, pc.yawDeg, 0), isSwat: !!pc.isSwat,
        wheels: [0,1,2,3].map(() => ({ steer: 0, spin: pc.spin, susp: 0 }))
      })) : [],
      camera: { mode: sim.camMode, fov: sim.camFov, pos: sim.camPos, rot: sim.camRot },
      hud: {
        speed: dispSpeed, unit: sim.useMph ? 'MPH' : 'KM/H',
        rpmNorm: clamp(sim.car.rpm / (c.redline + 300), 0, 1),
        shiftLight: sim.car.rpm >= c.redline * 0.92,
        gear: sim.car.gear === -1 ? 'R' : (sim.car.gear === 0 ? 'N' : String(sim.car.gear)),
        trans: sim.car.manualMode ? 'MANUAL' : 'AUTO',
        nitro: sim.car.nitro,
        posText: sim.activeMission ? 'MISSION' : (sim.raceMode === 'drift' ? `${Math.round(sim.car.driftScore)} PTS` : (sim.raceMode === 'freeroam' ? 'FREE ROAM' : getLiveStandings().posText)),
        lapText: sim.activeMission ? `${sim.missionTimeLeft.toFixed(1)}s LEFT` : (sim.raceMode === 'drift' ? `TARGET ${sim.race.driftTarget}` : (sim.raceMode === 'freeroam' ? (sim.activeCityName || 'BRASIL HORIZON') : `LAP ${sim.race.lap} / ${sim.race.totalLaps}`)),
        lapTime: fmtTime(sim.race.lapTime),
        bestTime: sim.race.bestTime > 0 ? fmtTime(sim.race.bestTime) : '--:--.---',
        totalTime: fmtTime(sim.race.totalTime),
        cpText: sim.activeMission ? `OBJ ${sim.missionTargetIdx+1}/${sim.activeMission.targets.length}` : (sim.gpsTarget ? 'GPS WAYPOINT' : `CP ${sim.race.nextCp + 1} / ${route.length}`),
        cpDist, cpBearing: 0, progress: prog, progressText: `${Math.round(prog * 100)}%`, nextCP: targetPt
      },
      audio: {
        engineHz: sim.onFoot ? 40 : (sim.car.rpm / 60) * 1.4, engineGain: sim.onFoot ? 0 : clamp(0.25 + (sim.car.rpm / c.redline) * 0.55, 0.2, 0.9),
        turboHz: lerp(1600, 4800, clamp(sim.car.turboBar / 1.6, 0, 1)), turboGain: sim.onFoot ? 0 : clamp(sim.car.turboBar * 0.35, 0, 0.5),
        screechGain: (!sim.onFoot && (sim.car.drifting || (sim.input.handbrake && sim.car.speedMs > 5))) ? 0.50 : 0,
        screechPitch: 1.0, wind: clamp((speedKmh - 80) / 260, 0, 0.4), gravel: sim.car.offRoad ? 0.45 : 0,
        nitro: sim.car.nitroActive ? 0.6 : 0, siren: sim.wantedStars > 0 ? 1 : 0, horn: sim.car.hornActive ? 1 : 0, crash: sim.car.crashImpulse,
        bov: 0, backfire: 0
      },
      effects: {
        nitroLen: sim.car.nitroActive ? 0.65 : 0, nitroInt: sim.car.nitroActive ? 0.95 : 0,
        backfire: 0, speedLines: clamp((speedKmh - 170) / 180 + (sim.car.nitroActive ? 0.35 : 0), 0, 1),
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
    if (a === 'closeMenu') { sim.menuActive = false; sim.screen = 'drive'; return { ok: true }; }
    if (a === 'openMenu') { sim.menuActive = true; return { ok: true }; }
    if (a === 'switchScreen') { sim.menuActive = false; sim.screen = body.screen === 'garage' ? 'garage' : 'drive'; return { ok: true }; }
    if (a === 'setRaceMode') {
      sim.menuActive = false;
      sim.onFoot = false;
      sim.activeMission = null;
      sim.raceMode = body.mode || 'circuit';
      sim.screen = 'drive';
      resetTrackCar(null);
      return { ok: true };
    }
    if (a === 'startMission') {
      const m = MISSIONS.find(x => x.id === body.missionId);
      if (!m) return { ok: false };
      sim.menuActive = false;
      sim.onFoot = false;
      sim.raceMode = 'freeroam';
      sim.screen = 'drive';
      sim.activeMission = m;
      sim.missionTimeLeft = m.timeLimit;
      sim.missionTargetIdx = 0;
      sim.parkHoldTimer = 0;
      sim.missionStartDrift = sim.car.driftScore;
      sim.gpsTarget = m.targets[0];
      sim.wantedStars = m.wantedOnStart || 0;
      sim.wantedTimer = 35;
      sim.dialogueBanner = m.dialogue ? { contact: m.contact || 'Dispatch', text: m.dialogue } : null;
      sim.dialogueTimer = 8.5;
      resetTrackCar(m.startPos, 0);
      return { ok: true };
    }
    if (a === 'newGame') { resetCareerProgress(true); return { ok: true }; }
    if (a === 'resetProgress') { resetCareerProgress(false); return { ok: true }; }
    if (a === 'toggleOnFoot') {
      if (sim.screen !== 'drive') return { ok: false };
      const actorPos = sim.onFoot ? sim.playerChar.pos : sim.car.pos;
      for (const sc of SERVICE_CENTRES) {
        if (Math.hypot(actorPos[0] - sc.pos[0], actorPos[1] - sc.pos[1]) < 15) {
          sim.car.integrity = 1.0; sim.screen = 'garage'; sim.menuActive = false; return { ok: true, screen: 'garage' };
        }
      }
      // Check Dealership / Garage interactions
      for (const d of DEALERSHIPS) {
        if (Math.hypot(actorPos[0] - d.pos[0], actorPos[1] - d.pos[1]) < 15) {
          sim.screen = 'garage'; sim.menuActive = false; return { ok: true, screen: 'garage' };
        }
      }
      for (const g of GARAGES) {
        if (Math.hypot(actorPos[0] - g.pos[0], actorPos[1] - g.pos[1]) < 15) {
          if (!g.owned) {
            if (sim.credits < g.price) return { ok: false, msg: 'Need $' + g.price.toLocaleString() };
            sim.credits -= g.price; g.owned = true; sim.ownedGarages.push(g.id); saveCareer();
          }
          sim.screen = 'garage'; sim.menuActive = false; return { ok: true, screen: 'garage' };
        }
      }
      if (!sim.onFoot) {
        if (sim.car.speedMs > 7.5) return { ok: false, msg: 'Slow down before exiting vehicle' };
        const rightAngle = (sim.car.yawDeg - 90) * DEG;
        sim.playerChar.pos = [sim.car.pos[0] + Math.cos(rightAngle) * 2.3, sim.car.pos[1] + Math.sin(rightAngle) * 2.3, 0.04];
        sim.playerChar.yawDeg = sim.car.yawDeg;
        sim.onFoot = true;
        sim.hasWalked = true;
        return { ok: true, onFoot: true };
      } else {
        if (Math.hypot(actorPos[0] - sim.car.pos[0], actorPos[1] - sim.car.pos[1]) < 6.5) {
          sim.onFoot = false;
          return { ok: true, onFoot: false };
        }
        for (const pk of parkedCars) {
          if (Math.hypot(actorPos[0] - pk.pos[0], actorPos[1] - pk.pos[1]) < 5.8) {
            const picked = CATALOG.find(x => x.id === pk.carId) || CATALOG[0];
            picked.owned = true; sim.selectedId = picked.id; sim.meshVersion++;
            sim.car.pos = [...pk.pos]; sim.car.yawDeg = pk.yawDeg; sim.car.vx = 0; sim.car.vy = 0;
            sim.onFoot = false;
            return { ok: true, onFoot: false };
          }
        }
        return { ok: false, msg: 'Move closer to a vehicle' };
      }
    }
    if (a === 'buyGarage') {
      const g = GARAGES.find(x => x.id === body.garageId);
      if (!g || g.owned) return { ok: false, msg: 'Already owned' };
      if (sim.credits < g.price) return { ok: false, msg: 'Insufficient credits' };
      sim.credits -= g.price; g.owned = true; sim.ownedGarages.push(g.id); saveCareer();
      return { ok: true };
    }
    if (a === 'abortMission') { sim.activeMission = null; sim.gpsTarget = null; sim.wantedStars = 0; return { ok: true }; }
    if (a === 'setControls') {
      if (typeof body.steerSensitivity === 'number') sim.controls.steerSensitivity = clamp(body.steerSensitivity, 0.2, 1.5);
      if (typeof body.steerLinearity === 'number') sim.controls.steerLinearity = clamp(body.steerLinearity, 1.0, 2.5);
      if (typeof body.brakePower === 'number') sim.controls.brakePower = clamp(body.brakePower, 0.7, 1.6);
      if (typeof body.stabilityAssist === 'boolean') sim.controls.stabilityAssist = body.stabilityAssist;
      return { ok: true, controls: sim.controls };
    }
    if (a === 'refuelEmergency') {
      if (sim.credits >= 250) sim.credits -= 250;
      sim.car.fuel = Math.min(1.0, sim.car.fuel + 0.35);
      return { ok: true };
    }
    if (a === 'dismissReward') { sim.lastReward = null; return { ok: true }; }
    if (a === 'setWeather') { if (WEATHER_PRESETS[body.weather]) sim.weather = body.weather; return { ok: true }; }
    if (a === 'setTimeOfDay') { sim.timeOfDay = clamp(Number(body.hour || 15.5), 0, 24); return { ok: true }; }
    if (a === 'setGps') { sim.gpsTarget = body.pos || null; return { ok: true }; }
    if (a === 'setBrazilCity') {
      // Set GPS highway destination to selected Brazilian city (NO instant teleport!)
      sim.activeMission = null;
      sim.screen = 'drive';
      sim.raceMode = 'freeroam';
      const lat = Number(body.lat || -23.55), lon = Number(body.lon || -46.63);
      let tgt = [0, 0, 0];
      if (lon > -44.0 && lat < -18.0) tgt = [1750, 350, 0];
      else if (lon > -46.6 && lat < -23.8) tgt = [550, -1300, 0];
      else if (lat > -17.5 && lon > -46.0) tgt = [450, 1800, 0];
      else if (lat > -17.5) tgt = [-550, 2000, 0];
      else if (lon < -47.0 && lat > -23.2) tgt = [-1500, 850, 0];
      else if (lat < -24.5) tgt = [-1650, -1100, 0];
      sim.gpsTarget = tgt;
      return { ok: true };
    }
    if (a === 'cycleCamera') { sim.camMode = (sim.camMode + 1) % 6; return { ok: true }; }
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
    if (a === 'garageSelect') {
      sim.selectedId = body.vehicleId; sim.meshVersion++;
      const selCar = CATALOG.find(x => x.id === sim.selectedId);
      if (selCar && selCar.owned) saveCareer();
      return { ok: true };
    }
    if (a === 'garageCompare') { sim.compareId = body.vehicleId; return { ok: true }; }
    if (a === 'garageAddCredits') { sim.credits += 100000; saveCareer(); return { ok: true }; }
    if (a === 'garageBuy') {
      if (c.owned) return { ok: false, msg: 'Already owned' };
      if (sim.credits < c.price) return { ok: false, msg: 'Insufficient credits' };
      sim.credits -= c.price; c.owned = true; sim.meshVersion++; saveCareer(); return { ok: true };
    }
    if (a === 'garageOrbit') { sim.showroom.orbitYaw = (sim.showroom.orbitYaw + (body.dy || 0)) % 360; sim.showroom.orbitPitch = clamp(sim.showroom.orbitPitch + (body.dp || 0), 3, 65); return { ok: true }; }
    if (a === 'garageZoom') { sim.showroom.zoom = clamp(sim.showroom.zoom + (body.dz || 0), 2.8, 8.5); return { ok: true }; }
    if (a === 'garageTurntable') { sim.showroom.autoRotate = !!body.auto; return { ok: true }; }
    if (a === 'garageInterior') { sim.showroom.interior = !!body.enter; return { ok: true }; }
    if (a === 'garagePaint') { p.paint = [body.r, body.g, body.b, 1.0]; p.finish = Math.round(body.finish || 0); saveCareer(); return { ok: true }; }
    if (a === 'garageNeon') { p.neon = !!body.enabled; p.neonColor = [body.r, body.g, body.b, 1.0]; sim.meshVersion++; saveCareer(); return { ok: true }; }
    if (a === 'garageTint') { p.tint = clamp(body.tint || 0, 0, 0.95); saveCareer(); return { ok: true }; }
    if (a === 'garagePart') {
      if (!c.owned) return { ok: false, msg: 'Buy vehicle first' };
      const v = Math.round(body.val || 0);
      if (body.kind === 'bodyKit') p.bodyKit = v;
      else if (body.kind === 'bumper') p.bumper = v;
      else if (body.kind === 'spoiler') p.spoiler = v;
      else if (body.kind === 'rim') p.rimStyle = v;
      else if (body.kind === 'tire') p.tire = v;
      else if (body.kind === 'exhaust') p.exhaust = v;
      else if (body.kind === 'engine') p.engStage = v;
      else if (body.kind === 'turbo') p.turboStage = v;
      else if (body.kind === 'brake') p.brakeStage = v;
      else if (body.kind === 'trans') p.transStage = v;
      else if (body.kind === 'susp') p.suspStage = v;
      sim.meshVersion++; saveCareer();
      return { ok: true };
    }
    if (a === 'importGeoJsonRoads') {
      const pts = Array.isArray(body.polylines) ? body.polylines : [];
      customRoadPolylines.length = 0;
      pts.slice(0, 400).forEach(pl => customRoadPolylines.push(pl));
      return { ok: true, count: customRoadPolylines.length };
    }
    if (a === 'garageTune') {
      p.rideHeightMm = body.rideHeightMm || 0; p.camber = body.camber || -1.2;
      p.finalDrive = body.finalDrive || 1.0; p.brakeBias = body.brakeBias || 0.64; p.diffLock = body.diffLock || 0.5;
      sim.meshVersion++; saveCareer();
      return { ok: true };
    }
    return { ok: true };
  }

  const KAGGLE_COLORS = [
    [0.86, 0.10, 0.12, 1], [0.96, 0.42, 0.04, 1], [0.08, 0.48, 0.88, 1],
    [0.92, 0.78, 0.08, 1], [0.84, 0.86, 0.90, 1], [0.14, 0.16, 0.22, 1], [0.12, 0.62, 0.42, 1]
  ];
  const AUTO_OWNED_KAGGLE = new Set([
    'k_lamborghini_huracan', 'k_mclaren_720s', 'k_ferrari_488_gtb', 'k_nissan_gt_r',
    'k_chevrolet_corvette', 'k_chevrolet_camaro', 'k_porsche_911', 'k_dodge_challenger'
  ]);

  function loadKaggleCatalog(entries) {
    if (!Array.isArray(entries) || !entries.length) return;
    const base = RAW_CATALOG.slice();
    const converted = entries.map((e, i) => {
      const sil = e.make === 'Lamborghini' || e.make === 'Ferrari' || e.make === 'McLaren' ? 'lambo_wedge'
        : (e.make === 'Porsche' ? 'gt_rear' : (e.make === 'Chevrolet' || e.make === 'Dodge' || e.make === 'Ford' ? 'muscle' : 'jdm_coupe'));
      const cls = e.hp >= 620 ? 'Supercar' : (e.bodyStyle === 'SUV' || e.bodyStyle === 'Pickup' ? 'SUV / Truck' : (e.hp >= 420 ? 'Sports Car' : 'Street'));
      const c = {
        id: e.id,
        name: `${e.make} ${e.model} (${e.year})`,
        manufacturer: e.make,
        class: cls,
        silhouette: sil,
        price: e.price,
        owned: AUTO_OWNED_KAGGLE.has(e.id) || e.price <= 65000,
        hp: e.hp,
        torque: Math.round(e.hp * 0.94),
        weight: e.weight,
        topSpeed: e.topSpeed,
        zeroTo100: e.zeroTo100,
        length: clamp(e.lM || 4.6, 3.4, 5.8),
        width: clamp(e.wM || 1.9, 1.65, 2.2),
        height: clamp(e.hM || 1.32, 1.08, 1.95),
        wheelbase: clamp((e.lM || 4.6) * 0.59, 2.2, 3.4),
        trackWidth: clamp((e.wM || 1.9) * 0.85, 1.45, 1.85),
        frontBias: e.drive === 'RWD' && e.hp >= 550 ? 0.44 : 0.52,
        tireR: clamp((e.wheelIn || 19) * 0.0175, 0.30, 0.38),
        redline: e.hp >= 550 ? 8500 : 7200,
        idle: 900,
        gears: [3.40, 2.28, 1.66, 1.28, 1.02, 0.84, 0.70],
        finalDrive: 3.70,
        hasTurbo: e.hp >= 350,
        maxBoost: e.hp >= 600 ? 1.5 : 1.0,
        maxSteerDeg: 33,
        grip: e.grip,
        driftRet: 0.73,
        noseSlope: sil === 'lambo_wedge' ? 0.52 : 0.32,
        cabinScale: e.bodyStyle === 'SUV' ? 1.12 : 0.98,
        paint: KAGGLE_COLORS[i % KAGGLE_COLORS.length],
        finish: 0,
        thumb: e.thumb || ''
      };
      ensureProfileFor(c);
      return c;
    });
    CATALOG = buildRankedCatalog(base.concat(converted));
    loadCareer();
  }

  window.ApexStandaloneSim = {
    loadKaggleCatalog,
    handle(path, opts) {
      const body = opts && opts.body ? JSON.parse(opts.body) : {};
      if (path === '/api/world') {
        const route = getActiveRoute();
        return {
          cityStreets: CITY_STREETS, highways: HIGHWAY_SEGMENTS, cities: WORLD_CITIES,
          petrolBunks: PETROL_BUNKS, tunnels: TUNNELS, bridges: BRIDGES, stuntRamps: STUNT_RAMPS,
          dealerships: DEALERSHIPS, garages: GARAGES, parkingLots: PARKING_LOTS,
          serviceCentres: SERVICE_CENTRES, parkingBuildings: PARKING_BUILDINGS,
          achievements: ACHIEVEMENTS_DEF,
          cityBlocks: CITY_BLOCKS, raceRoutes: RACE_ROUTES,
          customRoadPolylines, centerline: route, regions: WORLD_REGIONS, missions: MISSIONS,
          checkpoints: route.map((pos, index) => ({ index, pos })),
          catalog: CATALOG.map(c => ({ ...c, ...getStats(c.id) }))
        };
      }
      if (path.startsWith('/api/mesh')) {
        const car = CATALOG.find(x => x.id === sim.selectedId) || CATALOG[0];
        const chosen = path.includes('remote') ? CATALOG[1] : car;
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
