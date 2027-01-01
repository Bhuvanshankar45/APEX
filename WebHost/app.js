(() => {
  'use strict';

  // Auto-detect C++ local server vs static Vercel hosting
  let useStandaloneFallback = null;
  async function apiJson(path, opts) {
    if (useStandaloneFallback === true && window.ApexStandaloneSim) {
      return window.ApexStandaloneSim.handle(path, opts);
    }
    try {
      const res = await fetch(path, opts);
      const ct = res.headers.get('content-type') || '';
      if (res.ok && ct.includes('application/json')) {
        useStandaloneFallback = false;
        return await res.json();
      }
    } catch (_) {}
    useStandaloneFallback = true;
    return window.ApexStandaloneSim ? window.ApexStandaloneSim.handle(path, opts) : null;
  }

  const canvas = document.getElementById('glCanvas');
  const gl = canvas.getContext('webgl2', { antialias: true });
  if (!gl) {
    alert('WebGL2 is required to view the 3D showroom and test track.');
    return;
  }

  // ---- Minimal Matrix & Quaternion Math (UE5 Z-up -> WebGL Y-up view conversion) ----
  function mat4Perspective(fovDeg, aspect, near, far) {
    const f = 1.0 / Math.tan((fovDeg * Math.PI / 180) * 0.5);
    const nf = 1.0 / (near - far);
    return new Float32Array([
      f / aspect, 0, 0, 0,
      0, f, 0, 0,
      0, 0, (far + near) * nf, -1,
      0, 0, (2 * far * near) * nf, 0
    ]);
  }

  function mat4Mul(a, b) {
    const o = new Float32Array(16);
    for (let c = 0; c < 4; c++) {
      for (let r = 0; r < 4; r++) {
        o[c * 4 + r] =
          a[0 * 4 + r] * b[c * 4 + 0] +
          a[1 * 4 + r] * b[c * 4 + 1] +
          a[2 * 4 + r] * b[c * 4 + 2] +
          a[3 * 4 + r] * b[c * 4 + 3];
      }
    }
    return o;
  }

  // Convert UE5 (+X fwd, +Y right, +Z up) into WebGL (+X right, +Y up, -Z fwd)
  function ueToGlPos(p) { return [p[1], p[2], -p[0]]; }

  function quatRotateVec(q, v) {
    const qx = q[0], qy = q[1], qz = q[2], qw = q[3];
    const tx = 2 * (qy * v[2] - qz * v[1]);
    const ty = 2 * (qz * v[0] - qx * v[2]);
    const tz = 2 * (qx * v[1] - qy * v[0]);
    return [
      v[0] + qw * tx + (qy * tz - qz * ty),
      v[1] + qw * ty + (qz * tx - qx * tz),
      v[2] + qw * tz + (qx * ty - qy * tx)
    ];
  }

  function mat4LookAt(eye, target, up) {
    let zx = eye[0] - target[0], zy = eye[1] - target[1], zz = eye[2] - target[2];
    let zLen = Math.hypot(zx, zy, zz) || 1;
    zx /= zLen; zy /= zLen; zz /= zLen;
    let xx = up[1] * zz - up[2] * zy;
    let xy = up[2] * zx - up[0] * zz;
    let xz = up[0] * zy - up[1] * zx;
    let xLen = Math.hypot(xx, xy, xz) || 1;
    xx /= xLen; xy /= xLen; xz /= xLen;
    const yx = zy * xz - zz * xy;
    const yy = zz * xx - zx * xz;
    const yz = zx * xy - zy * xx;
    return new Float32Array([
      xx, yx, zx, 0,
      xy, yy, zy, 0,
      xz, yz, zz, 0,
      -(xx * eye[0] + xy * eye[1] + xz * eye[2]),
      -(yx * eye[0] + yy * eye[1] + yz * eye[2]),
      -(zx * eye[0] + zy * eye[1] + zz * eye[2]),
      1
    ]);
  }

  function buildModelMatrixUE(posUE, rotQuatUE) {
    const fwd = quatRotateVec(rotQuatUE, [1, 0, 0]);
    const right = quatRotateVec(rotQuatUE, [0, 1, 0]);
    const up = quatRotateVec(rotQuatUE, [0, 0, 1]);
    const gX = ueToGlPos(right);
    const gY = ueToGlPos(up);
    const gZ = ueToGlPos([-fwd[0], -fwd[1], -fwd[2]]);
    const gP = ueToGlPos(posUE);
    return new Float32Array([
      gX[0], gX[1], gX[2], 0,
      gY[0], gY[1], gY[2], 0,
      gZ[0], gZ[1], gZ[2], 0,
      gP[0], gP[1], gP[2], 1
    ]);
  }

  // ---- WebGL2 Shader Program ----
  const vsSrc = `#version 300 es
  layout(location=0) in vec3 aPosUE;
  layout(location=1) in vec3 aNormUE;
  uniform mat4 uViewProj;
  uniform mat4 uModel;
  out vec3 vNormal;
  out vec3 vWorldPos;
  void main() {
    vec3 posGL = vec3(aPosUE.y, aPosUE.z, -aPosUE.x);
    vec3 normGL = vec3(aNormUE.y, aNormUE.z, -aNormUE.x);
    vec4 wp = uModel * vec4(posGL, 1.0);
    vWorldPos = wp.xyz;
    vNormal = normalize(mat3(uModel) * normGL);
    gl_Position = uViewProj * wp;
  }`;

  const fsSrc = `#version 300 es
  precision highp float;
  in vec3 vNormal;
  in vec3 vWorldPos;
  uniform vec4 uColor;
  uniform vec3 uCamPos;
  uniform float uMetallic;
  uniform float uRoughness;
  uniform float uEmissive;
  out vec4 outColor;
  void main() {
    vec3 N = normalize(vNormal);
    vec3 V = normalize(uCamPos - vWorldPos);
    vec3 L1 = normalize(vec3(0.55, 0.85, 0.35));
    vec3 L2 = normalize(vec3(-0.6, 0.45, -0.6));
    float diff = max(dot(N, L1), 0.0) * 0.85 + max(dot(N, L2), 0.0) * 0.35 + 0.24;
    vec3 H = normalize(L1 + V);
    float shininess = mix(140.0, 12.0, uRoughness);
    float spec = pow(max(dot(N, H), 0.0), shininess) * mix(0.25, 1.3, uMetallic);
    float fresnel = pow(1.0 - max(dot(N, V), 0.0), 3.0) * (0.25 + 0.55 * uMetallic);
    vec3 skyReflect = mix(vec3(0.14, 0.22, 0.35), vec3(0.65, 0.82, 1.0), clamp(N.y * 0.5 + 0.5, 0.0, 1.0));
    vec3 col = uColor.rgb * diff + vec3(1.0, 0.98, 0.95) * spec + skyReflect * fresnel * (1.0 - uRoughness * 0.7);
    col += uColor.rgb * uEmissive;
    outColor = vec4(col, uColor.a);
  }`;

  function compileShader(type, src) {
    const s = gl.createShader(type);
    gl.shaderSource(s, src);
    gl.compileShader(s);
    return s;
  }
  const prog = gl.createProgram();
  gl.attachShader(prog, compileShader(gl.VERTEX_SHADER, vsSrc));
  gl.attachShader(prog, compileShader(gl.FRAGMENT_SHADER, fsSrc));
  gl.linkProgram(prog);
  gl.useProgram(prog);

  const uViewProj = gl.getUniformLocation(prog, 'uViewProj');
  const uModel = gl.getUniformLocation(prog, 'uModel');
  const uColor = gl.getUniformLocation(prog, 'uColor');
  const uCamPos = gl.getUniformLocation(prog, 'uCamPos');
  const uMetallic = gl.getUniformLocation(prog, 'uMetallic');
  const uRoughness = gl.getUniformLocation(prog, 'uRoughness');
  const uEmissive = gl.getUniformLocation(prog, 'uEmissive');

  function uploadMesh(m) {
    const vao = gl.createVertexArray();
    gl.bindVertexArray(vao);
    const vbo = gl.createBuffer();
    gl.bindBuffer(gl.ARRAY_BUFFER, vbo);
    gl.bufferData(gl.ARRAY_BUFFER, new Float32Array(m.verts), gl.STATIC_DRAW);
    gl.enableVertexAttribArray(0);
    gl.vertexAttribPointer(0, 3, gl.FLOAT, false, 0, 0);

    const nbo = gl.createBuffer();
    gl.bindBuffer(gl.ARRAY_BUFFER, nbo);
    gl.bufferData(gl.ARRAY_BUFFER, new Float32Array(m.norms), gl.STATIC_DRAW);
    gl.enableVertexAttribArray(1);
    gl.vertexAttribPointer(1, 3, gl.FLOAT, false, 0, 0);

    const ibo = gl.createBuffer();
    gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, ibo);
    gl.bufferData(gl.ELEMENT_ARRAY_BUFFER, new Uint16Array(m.tris), gl.STATIC_DRAW);

    return { vao, count: m.tris.length, section: m.section };
  }

  function makeBoxMesh(cx, cy, cz, hx, hy, hz) {
    const x0 = cx - hx, x1 = cx + hx, y0 = cy - hy, y1 = cy + hy, z0 = cz - hz, z1 = cz + hz;
    const verts = [], norms = [], tris = [];
    const quad = (p0, p1, p2, p3, n) => {
      const b = verts.length / 3;
      verts.push(...p0, ...p1, ...p2, ...p3);
      for (let i = 0; i < 4; i++) norms.push(...n);
      tris.push(b, b + 1, b + 2, b, b + 2, b + 3);
    };
    quad([x1,y0,z0],[x1,y1,z0],[x1,y1,z1],[x1,y0,z1],[1,0,0]);
    quad([x0,y1,z0],[x0,y0,z0],[x0,y0,z1],[x0,y1,z1],[-1,0,0]);
    quad([x0,y0,z0],[x1,y0,z0],[x1,y0,z1],[x0,y0,z1],[0,-1,0]);
    quad([x1,y1,z0],[x0,y1,z0],[x0,y1,z1],[x1,y1,z1],[0,1,0]);
    quad([x0,y0,z1],[x1,y0,z1],[x1,y1,z1],[x0,y1,z1],[0,0,1]);
    quad([x0,y1,z0],[x1,y1,z0],[x1,y0,z0],[x0,y0,z0],[0,0,-1]);
    return uploadMesh({ verts, norms, tris, section: 0 });
  }

  const unitBoxMesh = makeBoxMesh(0, 0, 0, 0.5, 0.5, 0.5);
  const floorMesh = makeBoxMesh(0, 0, -0.05, 650, 650, 0.05);
  const turntableMesh = makeBoxMesh(0, 0, -0.04, 2.8, 2.8, 0.04);

  // ---- World / Track Geometry ----
  let worldData = null;
  let trackAsphaltMesh = null;
  let trackBarrierMesh = null;
  let cpMeshes = [];
  let playerMeshes = null;
  let remoteMeshes = null;
  let loadedMeshVersion = -1;
  const skidSegments = [];
  const smokeParticles = [];

  function buildTrackMeshes(world) {
    const pts = world.centerline;
    const hw = world.trackHalfWidth;
    const verts = [], norms = [], tris = [];
    const bVerts = [], bNorms = [], bTris = [];

    for (let i = 0; i < pts.length; i++) {
      const p0 = pts[i];
      const p1 = pts[(i + 1) % pts.length];
      const dx = p1[0] - p0[0], dy = p1[1] - p0[1];
      const len = Math.hypot(dx, dy) || 1;
      const rx = -dy / len, ry = dx / len;
      const base = verts.length / 3;
      verts.push(
        p0[0] - rx * hw, p0[1] - ry * hw, 0.01,
        p0[0] + rx * hw, p0[1] + ry * hw, 0.01,
        p1[0] + rx * hw, p1[1] + ry * hw, 0.01,
        p1[0] - rx * hw, p1[1] - ry * hw, 0.01
      );
      for (let k = 0; k < 4; k++) norms.push(0, 0, 1);
      tris.push(base, base + 1, base + 2, base, base + 2, base + 3);

      // Outer & inner barriers at hw + 5.0m
      const bw = hw + 5.0;
      for (const side of [-1, 1]) {
        const bb = bVerts.length / 3;
        bVerts.push(
          p0[0] + rx * bw * side, p0[1] + ry * bw * side, 0.0,
          p0[0] + rx * bw * side, p0[1] + ry * bw * side, 1.1,
          p1[0] + rx * bw * side, p1[1] + ry * bw * side, 1.1,
          p1[0] + rx * bw * side, p1[1] + ry * bw * side, 0.0
        );
        for (let k = 0; k < 4; k++) bNorms.push(-rx * side, -ry * side, 0);
        bTris.push(bb, bb + 1, bb + 2, bb, bb + 2, bb + 3);
      }
    }
    trackAsphaltMesh = uploadMesh({ verts, norms, tris, section: 0 });
    trackBarrierMesh = uploadMesh({ verts: bVerts, norms: bNorms, tris: bTris, section: 0 });
    cpMeshes = world.checkpoints.map(cp => cp);
  }

  async function refreshVehicleMeshes(target, storeFn) {
    const data = await apiJson('/api/mesh?target=' + target);
    const compiled = {
      meta: data,
      chassis: data.chassisSections.map(uploadMesh),
      steeringWheel: uploadMesh(data.steeringWheelMesh),
      wheels: data.wheels.map(parts => parts.map(uploadMesh))
    };
    storeFn(compiled);
    loadedMeshVersion = data.meshVersion;
  }

  function drawVehicle(meshSet, posUE, rotQuatUE, wheelStates, steerWheelDeg, app, lighting) {
    if (!meshSet) return;
    const carMat = buildModelMatrixUE(posUE, rotQuatUE);

    // Draw Chassis Sections
    for (const sec of meshSet.chassis) {
      let col = [0.5, 0.5, 0.55, 1.0], met = 0.4, rough = 0.4, em = 0.0;
      switch (sec.section) {
        case 0: col = app.paint; met = app.metallic; rough = app.roughness; break; // Exterior
        case 1: col = [0.06, 0.09, 0.14, 0.35 + app.tint * 0.6]; met = 0.9; rough = 0.05; break; // Glass
        case 2: col = [0.12, 0.13, 0.15, 1.0]; met = 0.2; rough = 0.7; break; // Interior Cockpit
        case 4: col = [0.18, 0.18, 0.22, 1.0]; met = 0.1; rough = 0.85; break; // Seats
        case 5: case 6: col = [0.10, 0.10, 0.12, 1.0]; met = 0.5; rough = 0.3; break; // BodyKit / Spoiler
        case 7: col = [0.78, 0.80, 0.84, 1.0]; met = 0.95; rough = 0.12; break; // Exhaust
        case 8: // Headlights
          col = lighting && lighting.headLow ? [1.0, 0.98, 0.88, 1.0] : [0.75, 0.8, 0.85, 1.0];
          em = lighting && lighting.headHigh ? 1.8 : (lighting && lighting.headLow ? 1.0 : 0.0);
          break;
        case 9: // Taillights / Brake Bar
          col = [0.95, 0.08, 0.08, 1.0];
          em = lighting && lighting.brake ? 1.9 : 0.35;
          break;
        case 10: // Indicators
          col = [1.0, 0.58, 0.05, 1.0];
          em = (lighting && (lighting.leftBlink || lighting.rightBlink)) ? 1.6 : 0.1;
          break;
        case 11: // Underbody Neon
          col = app.neonColor;
          em = app.neonOn ? 1.7 : 0.0;
          break;
      }
      gl.uniformMatrix4fv(uModel, false, carMat);
      gl.uniform4fv(uColor, col);
      gl.uniform1f(uMetallic, met);
      gl.uniform1f(uRoughness, rough);
      gl.uniform1f(uEmissive, em);
      gl.bindVertexArray(sec.vao);
      gl.drawElements(gl.TRIANGLES, sec.count, gl.UNSIGNED_SHORT, 0);
    }

    // Steering wheel with dynamic rotation
    {
      const piv = meshSet.meta.steeringWheelPivot;
      const rad = -steerWheelDeg * Math.PI / 180;
      const qSteer = [Math.sin(rad * 0.5), 0, 0, Math.cos(rad * 0.5)];
      const combinedQ = quatMul(rotQuatUE, qSteer);
      const worldPiv = quatRotateVec(rotQuatUE, piv);
      const swMat = buildModelMatrixUE(
        [posUE[0] + worldPiv[0], posUE[1] + worldPiv[1], posUE[2] + worldPiv[2]],
        combinedQ
      );
      gl.uniformMatrix4fv(uModel, false, swMat);
      gl.uniform4fv(uColor, [0.16, 0.16, 0.18, 1.0]);
      gl.uniform1f(uMetallic, 0.3);
      gl.uniform1f(uRoughness, 0.5);
      gl.uniform1f(uEmissive, 0.0);
      gl.bindVertexArray(meshSet.steeringWheel.vao);
      gl.drawElements(gl.TRIANGLES, meshSet.steeringWheel.count, gl.UNSIGNED_SHORT, 0);
    }

    // 4 Articulated Wheels
    const m = meshSet.meta;
    const frontX = m.wheelbase * (1.0 - m.frontWeightBias);
    const rearX = -m.wheelbase * m.frontWeightBias;
    const halfT = m.trackWidth * 0.5;
    const localWheels = [
      [frontX, -halfT, m.tireRadius],
      [frontX,  halfT, m.tireRadius],
      [rearX,  -halfT, m.tireRadius],
      [rearX,   halfT, m.tireRadius]
    ];

    for (let w = 0; w < 4; w++) {
      const ws = wheelStates ? wheelStates[w] : { steer: 0, spin: 0, susp: 0, brakeGlow: 0 };
      const lw = [localWheels[w][0], localWheels[w][1], localWheels[w][2] + (ws.susp || 0)];
      const wpOffset = quatRotateVec(rotQuatUE, lw);
      const wWorldPos = [posUE[0] + wpOffset[0], posUE[1] + wpOffset[1], posUE[2] + wpOffset[2]];
      const steerRad = (ws.steer || 0) * Math.PI / 180;
      const spinRad = -(ws.spin || 0);
      const qSteer = [0, 0, Math.sin(steerRad * 0.5), Math.cos(steerRad * 0.5)];
      const qSpin = [0, Math.sin(spinRad * 0.5), 0, Math.cos(spinRad * 0.5)];
      const wRot = quatMul(rotQuatUE, quatMul(qSteer, qSpin));
      const wMat = buildModelMatrixUE(wWorldPos, wRot);

      for (const part of meshSet.wheels[w]) {
        let col = [0.1, 0.1, 0.11, 1.0], met = 0.1, rough = 0.85, em = 0.0;
        if (part.section === 13) { col = app.rimColor; met = 0.9; rough = 0.18; }
        else if (part.section === 14) {
          const g = ws.brakeGlow || 0;
          col = [app.caliper[0] + g * 0.8, app.caliper[1] + g * 0.25, app.caliper[2], 1.0];
          em = g * 1.4;
          met = 0.7; rough = 0.3;
        }
        gl.uniformMatrix4fv(uModel, false, wMat);
        gl.uniform4fv(uColor, col);
        gl.uniform1f(uMetallic, met);
        gl.uniform1f(uRoughness, rough);
        gl.uniform1f(uEmissive, em);
        gl.bindVertexArray(part.vao);
        gl.drawElements(gl.TRIANGLES, part.count, gl.UNSIGNED_SHORT, 0);
      }
    }
  }

  function quatMul(a, b) {
    return [
      a[3]*b[0] + a[0]*b[3] + a[1]*b[2] - a[2]*b[1],
      a[3]*b[1] - a[0]*b[2] + a[1]*b[3] + a[2]*b[0],
      a[3]*b[2] + a[0]*b[1] - a[1]*b[0] + a[2]*b[3],
      a[3]*b[3] - a[0]*b[0] - a[1]*b[1] - a[2]*b[2]
    ];
  }

  // ---- Web Audio Synthesizer driven by C++ FVehicleAudioFrameState ----
  let audioCtx = null, engineOsc = null, engineSub = null, engineGain = null, turboOsc = null, turboGain = null;
  let noiseGain = null, screechOsc = null, screechGain = null;
  let audioEnabled = false;

  function toggleAudio() {
    if (!audioCtx) {
      audioCtx = new (window.AudioContext || window.webkitAudioContext)();
      engineOsc = audioCtx.createOscillator(); engineOsc.type = 'sawtooth';
      engineSub = audioCtx.createOscillator(); engineSub.type = 'triangle';
      const lp = audioCtx.createBiquadFilter(); lp.type = 'lowpass'; lp.frequency.value = 650;
      engineGain = audioCtx.createGain(); engineGain.gain.value = 0;
      engineOsc.connect(lp); engineSub.connect(lp); lp.connect(engineGain); engineGain.connect(audioCtx.destination);
      engineOsc.start(); engineSub.start();

      turboOsc = audioCtx.createOscillator(); turboOsc.type = 'sine';
      turboGain = audioCtx.createGain(); turboGain.gain.value = 0;
      turboOsc.connect(turboGain); turboGain.connect(audioCtx.destination);
      turboOsc.start();

      screechOsc = audioCtx.createOscillator(); screechOsc.type = 'sawtooth';
      screechGain = audioCtx.createGain(); screechGain.gain.value = 0;
      screechOsc.connect(screechGain); screechGain.connect(audioCtx.destination);
      screechOsc.start();

      // White noise node for wind/gravel/nitro
      const buf = audioCtx.createBuffer(1, audioCtx.sampleRate * 2, audioCtx.sampleRate);
      const ch = buf.getChannelData(0);
      for (let i = 0; i < ch.length; i++) ch[i] = Math.random() * 2 - 1;
      const nSrc = audioCtx.createBufferSource(); nSrc.buffer = buf; nSrc.loop = true;
      noiseGain = audioCtx.createGain(); noiseGain.gain.value = 0;
      nSrc.connect(noiseGain); noiseGain.connect(audioCtx.destination);
      nSrc.start();
    }
    audioEnabled = !audioEnabled;
    if (audioEnabled && audioCtx.state === 'suspended') audioCtx.resume();
    if (!audioEnabled && engineGain) {
      engineGain.gain.value = 0; turboGain.gain.value = 0; screechGain.gain.value = 0; noiseGain.gain.value = 0;
    }
    document.getElementById('btnAudioToggle').textContent = audioEnabled ? 'AUDIO: ON' : 'AUDIO: OFF';
    document.getElementById('btnAudioToggle').classList.toggle('active', audioEnabled);
  }

  function updateWebAudio(a, isDrive) {
    if (!audioEnabled || !audioCtx || !isDrive) {
      if (engineGain) {
        engineGain.gain.value = 0; turboGain.gain.value = 0; screechGain.gain.value = 0; noiseGain.gain.value = 0;
      }
      return;
    }
    const t = audioCtx.currentTime;
    engineOsc.frequency.setTargetAtTime(Math.max(25, a.engineHz), t, 0.02);
    engineSub.frequency.setTargetAtTime(Math.max(15, a.engineHz * 0.5), t, 0.02);
    engineGain.gain.setTargetAtTime(a.engineGain * 0.14, t, 0.03);
    turboOsc.frequency.setTargetAtTime(a.turboHz, t, 0.03);
    turboGain.gain.setTargetAtTime(a.turboGain * 0.04, t, 0.03);
    screechOsc.frequency.setTargetAtTime(1150 * a.screechPitch, t, 0.02);
    screechGain.gain.setTargetAtTime(a.screechGain * 0.05, t, 0.02);
    noiseGain.gain.setTargetAtTime((a.wind + a.gravel + a.nitro + a.bov * 0.5 + a.backfire * 0.4) * 0.08, t, 0.02);
  }

  // ---- Input Handling (Keyboard + Gamepad + Touch + Mouse Look/Orbit) ----
  const keys = {};
  const touchState = { left: false, right: false, gas: false, brake: false, handbrake: false, nitro: false };
  let lookYaw = 0, lookPitch = 0, isDragging = false, lastMouseX = 0, lastMouseY = 0;
  let currentScreen = 'drive';

  const postAction = async (payload) => {
    return await apiJson('/api/action', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify(payload)
    });
  };

  window.addEventListener('keydown', e => {
    if (keys[e.code]) return;
    keys[e.code] = true;
    if (e.code === 'KeyC') postAction({ action: 'cycleCamera' });
    if (e.code === 'KeyE') postAction({ action: 'shiftUp' });
    if (e.code === 'KeyQ') postAction({ action: 'shiftDown' });
    if (e.code === 'KeyT') postAction({ action: 'toggleTrans' });
    if (e.code === 'KeyL') postAction({ action: 'toggleHeadlights' });
    if (e.code === 'KeyK') postAction({ action: 'toggleHighBeam' });
    if (e.code === 'KeyZ') postAction({ action: 'leftInd' });
    if (e.code === 'KeyX') postAction({ action: 'rightInd' });
    if (e.code === 'KeyH') postAction({ action: 'hazards' });
    if (e.code === 'KeyR') postAction({ action: 'resetTrack' });
  });
  window.addEventListener('keyup', e => { keys[e.code] = false; });

  canvas.addEventListener('mousedown', e => { isDragging = true; lastMouseX = e.clientX; lastMouseY = e.clientY; });
  window.addEventListener('mouseup', () => { isDragging = false; lookYaw = 0; lookPitch = 0; });
  window.addEventListener('mousemove', e => {
    if (!isDragging) return;
    const dx = e.clientX - lastMouseX;
    const dy = e.clientY - lastMouseY;
    lastMouseX = e.clientX; lastMouseY = e.clientY;
    if (currentScreen === 'garage') {
      postAction({ action: 'garageOrbit', dy: dx * 0.45, dp: dy * 0.35 });
    } else {
      lookYaw = Math.max(-120, Math.min(120, lookYaw + dx * 0.35));
      lookPitch = Math.max(-25, Math.min(35, lookPitch - dy * 0.25));
    }
  });
  canvas.addEventListener('wheel', e => {
    if (currentScreen === 'garage') {
      postAction({ action: 'garageZoom', dz: e.deltaY * 0.005 });
    }
  });

  // Touch buttons
  document.querySelectorAll('.touch-btn').forEach(btn => {
    const act = btn.dataset.action;
    const set = v => { touchState[act] = v; };
    btn.addEventListener('pointerdown', e => { e.preventDefault(); set(true); });
    btn.addEventListener('pointerup', () => set(false));
    btn.addEventListener('pointerleave', () => set(false));
  });

  function sendInputFrame() {
    if (currentScreen !== 'drive') return;
    let throttle = (keys['KeyW'] || keys['ArrowUp'] || touchState.gas) ? 1 : 0;
    let brake = (keys['KeyS'] || keys['ArrowDown'] || touchState.brake) ? 1 : 0;
    let steer = ((keys['KeyD'] || keys['ArrowRight'] || touchState.right) ? 1 : 0) -
                ((keys['KeyA'] || keys['ArrowLeft'] || touchState.left) ? 1 : 0);
    let handbrake = !!(keys['Space'] || touchState.handbrake);
    let nitro = !!(keys['ShiftLeft'] || keys['ShiftRight'] || touchState.nitro);

    const gps = navigator.getGamepads ? navigator.getGamepads() : [];
    const gp = gps && gps[0];
    if (gp) {
      if (Math.abs(gp.axes[0]) > 0.08) steer = gp.axes[0];
      if (gp.buttons[7] && gp.buttons[7].value > 0.05) throttle = gp.buttons[7].value;
      if (gp.buttons[6] && gp.buttons[6].value > 0.05) brake = gp.buttons[6].value;
      if (gp.buttons[0] && gp.buttons[0].pressed) handbrake = true;
      if (gp.buttons[2] && gp.buttons[2].pressed) nitro = true;
    }

    apiJson('/api/input', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ throttle, brake, steer, handbrake, nitro, lookYaw, lookPitch })
    }).catch(() => {});
  }

  // ---- UI Button Wiring (Every button wired to real backend actions) ----
  document.getElementById('btnModeDrive').onclick = () => postAction({ action: 'switchScreen', screen: 'drive' });
  document.getElementById('btnModeGarage').onclick = () => postAction({ action: 'switchScreen', screen: 'garage' });
  document.getElementById('btnAudioToggle').onclick = toggleAudio;
  document.getElementById('btnTouchToggle').onclick = () => {
    document.getElementById('touchOverlay').classList.toggle('hidden');
  };
  document.getElementById('btnCamCycle').onclick = () => postAction({ action: 'cycleCamera' });
  document.getElementById('btnTransMode').onclick = () => postAction({ action: 'toggleTrans' });
  document.getElementById('btnShiftDown').onclick = () => postAction({ action: 'shiftDown' });
  document.getElementById('btnShiftUp').onclick = () => postAction({ action: 'shiftUp' });
  document.getElementById('btnLights').onclick = () => postAction({ action: 'toggleHeadlights' });
  document.getElementById('btnLeftInd').onclick = () => postAction({ action: 'leftInd' });
  document.getElementById('btnRightInd').onclick = () => postAction({ action: 'rightInd' });
  document.getElementById('btnABS').onclick = () => postAction({ action: 'toggleABS' });
  document.getElementById('btnTCS').onclick = () => postAction({ action: 'toggleTCS' });
  document.getElementById('btnSpeedUnit').onclick = () => postAction({ action: 'toggleMph' });
  document.getElementById('btnRepair').onclick = () => postAction({ action: 'repair' });
  document.getElementById('btnReset').onclick = () => postAction({ action: 'resetTrack' });

  // Garage UI events
  let autoRotate = true, interiorView = false;
  document.getElementById('btnAddCredits').onclick = () => postAction({ action: 'garageAddCredits' });
  document.getElementById('btnAutoRotate').onclick = () => {
    autoRotate = !autoRotate;
    postAction({ action: 'garageTurntable', auto: autoRotate });
    document.getElementById('btnAutoRotate').classList.toggle('active', autoRotate);
  };
  document.getElementById('btnInteriorView').onclick = () => {
    interiorView = !interiorView;
    postAction({ action: 'garageInterior', enter: interiorView });
    document.getElementById('btnInteriorView').classList.toggle('active', interiorView);
  };
  document.getElementById('btnBuyCar').onclick = async () => {
    const r = await postAction({ action: 'garageBuy' });
    document.getElementById('garageMsg').textContent = r.ok ? 'Vehicle purchased!' : (r.msg || 'Purchase failed');
    await loadWorld();
  };
  document.getElementById('btnDriveCar').onclick = async () => {
    const r = await postAction({ action: 'spawnToTrack' });
    if (!r.ok) document.getElementById('garageMsg').textContent = r.msg || 'Own car first';
  };
  document.getElementById('compareSelect').onchange = e => postAction({ action: 'garageCompare', vehicleId: e.target.value });

  document.querySelectorAll('.tab-btn').forEach(tb => {
    tb.onclick = () => {
      document.querySelectorAll('.tab-btn').forEach(b => b.classList.remove('active'));
      tb.classList.add('active');
      document.getElementById('tabVisual').classList.toggle('hidden', tb.dataset.tab !== 'visual');
      document.getElementById('tabUpgrades').classList.toggle('hidden', tb.dataset.tab !== 'upgrades');
      document.getElementById('tabTuning').classList.toggle('hidden', tb.dataset.tab !== 'tuning');
    };
  });

  const hexToRgb = hex => [
    parseInt(hex.slice(1, 3), 16) / 255,
    parseInt(hex.slice(3, 5), 16) / 255,
    parseInt(hex.slice(5, 7), 16) / 255
  ];
  const pushPaint = () => {
    const [r, g, b] = hexToRgb(document.getElementById('paintPicker').value);
    postAction({ action: 'garagePaint', r, g, b, finish: parseFloat(document.getElementById('finishSelect').value) });
  };
  document.getElementById('paintPicker').oninput = pushPaint;
  document.getElementById('finishSelect').onchange = pushPaint;

  const pushPart = async (kind, val) => {
    const r = await postAction({ action: 'garagePart', kind, val: parseFloat(val) });
    document.getElementById('garageMsg').textContent = r.ok ? 'Equipped!' : (r.msg || 'Cannot equip');
  };
  document.getElementById('bodyKitSelect').onchange = e => pushPart('bodyKit', e.target.value);
  document.getElementById('spoilerSelect').onchange = e => pushPart('spoiler', e.target.value);
  document.getElementById('rimSelect').onchange = e => pushPart('rim', e.target.value);
  document.getElementById('tireSelect').onchange = e => pushPart('tire', e.target.value);
  document.getElementById('exhaustSelect').onchange = e => pushPart('exhaust', e.target.value);
  document.querySelectorAll('#tabUpgrades select').forEach(sel => {
    sel.onchange = e => pushPart(sel.dataset.part, e.target.value);
  });

  const pushNeon = () => {
    const [r, g, b] = hexToRgb(document.getElementById('neonPicker').value);
    postAction({ action: 'garageNeon', enabled: document.getElementById('neonCheck').checked, r, g, b });
  };
  document.getElementById('neonCheck').onchange = pushNeon;
  document.getElementById('neonPicker').oninput = pushNeon;
  document.getElementById('tintRange').oninput = e => postAction({ action: 'garageTint', tint: parseFloat(e.target.value) });

  const pushTune = () => {
    const ride = parseFloat(document.getElementById('tuneRide').value);
    const camber = parseFloat(document.getElementById('tuneCamber').value);
    const fd = parseFloat(document.getElementById('tuneFinalDrive').value);
    const bb = parseFloat(document.getElementById('tuneBrakeBias').value);
    const dl = parseFloat(document.getElementById('tuneDiffLock').value);
    document.getElementById('lblRide').textContent = ride.toFixed(0);
    document.getElementById('lblCamber').textContent = camber.toFixed(1);
    document.getElementById('lblFinalDrive').textContent = fd.toFixed(2);
    document.getElementById('lblBrakeBias').textContent = Math.round(bb * 100);
    document.getElementById('lblDiffLock').textContent = Math.round(dl * 100);
    postAction({ action: 'garageTune', rideHeightMm: ride, camber, finalDrive: fd, brakeBias: bb, diffLock: dl });
  };
  ['tuneRide', 'tuneCamber', 'tuneFinalDrive', 'tuneBrakeBias', 'tuneDiffLock'].forEach(id => {
    document.getElementById(id).oninput = pushTune;
  });

  // ---- Mini-map Renderer ----
  const mmCanvas = document.getElementById('minimapCanvas');
  const mmCtx = mmCanvas.getContext('2d');
  function drawMiniMap(s) {
    if (!worldData) return;
    const W = mmCanvas.width, H = mmCanvas.height;
    mmCtx.clearRect(0, 0, W, H);
    const pts = worldData.centerline;
    const toMM = p => [W * 0.5 + (p[0] / 360) * (W * 0.44), H * 0.85 - (p[1] / 360) * (H * 0.72)];

    mmCtx.strokeStyle = 'rgba(130, 170, 220, 0.45)';
    mmCtx.lineWidth = 4;
    mmCtx.beginPath();
    pts.forEach((p, idx) => {
      const [x, y] = toMM(p);
      if (idx === 0) mmCtx.moveTo(x, y); else mmCtx.lineTo(x, y);
    });
    mmCtx.closePath();
    mmCtx.stroke();

    // Next checkpoint
    const [cx, cy] = toMM(s.hud.nextCP);
    mmCtx.fillStyle = '#ffd740';
    mmCtx.beginPath(); mmCtx.arc(cx, cy, 4.5, 0, Math.PI * 2); mmCtx.fill();

    // Remote ghost
    const [rx, ry] = toMM(s.remote.pos);
    mmCtx.fillStyle = '#ff5252';
    mmCtx.beginPath(); mmCtx.arc(rx, ry, 4.5, 0, Math.PI * 2); mmCtx.fill();

    // Local player
    const [px, py] = toMM(s.vehicle.pos);
    mmCtx.fillStyle = '#00e5ff';
    mmCtx.beginPath(); mmCtx.arc(px, py, 5.5, 0, Math.PI * 2); mmCtx.fill();
  }

  // ---- HUD & Garage UI Synchronization ----
  const camNames = ['CHASE', 'COCKPIT', 'HOOD', 'BUMPER', 'CINEMATIC'];
  let garageCarMesh = null;

  function syncUI(s) {
    currentScreen = s.screen;
    document.getElementById('btnModeDrive').classList.toggle('active', s.screen === 'drive');
    document.getElementById('btnModeGarage').classList.toggle('active', s.screen === 'garage');
    document.getElementById('driveHud').classList.toggle('hidden', s.screen !== 'drive');
    document.getElementById('garageUi').classList.toggle('hidden', s.screen !== 'garage');

    document.getElementById('activeCarName').textContent = s.vehicle.name;
    document.getElementById('btnCamCycle').textContent = 'CAM: ' + (camNames[s.camera.mode] || 'CHASE') + ' [C]';

    if (s.screen === 'drive') {
      document.getElementById('hudSpeed').textContent = s.hud.speed;
      document.getElementById('hudSpeedUnit').textContent = s.hud.unit;
      document.getElementById('hudGear').textContent = s.hud.gear;
      document.getElementById('hudTransBadge').textContent = s.hud.trans;
      document.getElementById('btnTransMode').textContent = s.hud.trans + ' [T]';
      document.getElementById('hudGearBox').classList.toggle('shift-warn', s.hud.shiftLight);
      document.getElementById('hudRpmBar').style.width = Math.round(s.hud.rpmNorm * 100) + '%';
      document.getElementById('hudRpmVal').textContent = Math.round(s.vehicle.rpm);
      document.getElementById('hudNitroBar').style.width = Math.round(s.hud.nitro * 100) + '%';
      document.getElementById('hudBoostVal').textContent = s.vehicle.turboBar.toFixed(1) + ' bar';

      document.getElementById('hudPosition').textContent = s.hud.posText;
      document.getElementById('hudLap').textContent = s.hud.lapText;
      document.getElementById('hudLapTime').textContent = s.hud.lapTime;
      document.getElementById('hudBestTime').textContent = s.hud.bestTime;
      document.getElementById('hudTotalTime').textContent = s.hud.totalTime;
      document.getElementById('hudCheckpoint').textContent = s.hud.cpText;
      document.getElementById('hudCpDist').textContent = Math.round(s.hud.cpDist) + ' m';
      document.getElementById('hudProgressText').textContent = s.hud.progressText;
      document.getElementById('hudProgressBar').style.width = Math.round(s.hud.progress * 100) + '%';

      document.getElementById('btnABS').classList.toggle('active', s.vehicle.absOn);
      document.getElementById('btnTCS').classList.toggle('active', s.vehicle.tcsOn);
      document.getElementById('btnLights').classList.toggle('active', s.vehicle.lighting.headLow);
      document.getElementById('pillABS').classList.toggle('lit', s.vehicle.wheels.some(w => w.abs));
      document.getElementById('pillTCS').classList.toggle('lit', s.vehicle.wheels.some(w => w.tcs));
      document.getElementById('pillDrift').classList.toggle('drift', s.vehicle.drifting);
      document.getElementById('pillDmg').textContent = Math.round(s.vehicle.integrity * 100) + '%';
      document.getElementById('speedLinesOverlay').style.opacity = (s.effects.speedLines * 0.85).toFixed(2);
      drawMiniMap(s);
    } else {
      const g = s.garage;
      document.getElementById('garageCredits').textContent = '$' + g.credits.toLocaleString();
      document.getElementById('btnBuyCar').textContent = g.owned ? 'OWNED' : 'PURCHASE CAR';
      document.getElementById('btnBuyCar').disabled = g.owned;
      document.getElementById('garageStats').innerHTML =
        `<div>Power: <strong>${Math.round(g.stats.hp)} HP</strong></div>` +
        `<div>Torque: <strong>${Math.round(g.stats.torque)} Nm</strong></div>` +
        `<div>Top Speed: <strong>${Math.round(g.stats.topSpeed)} km/h</strong></div>` +
        `<div>0-100: <strong>${g.stats.zeroTo100.toFixed(2)}s</strong></div>` +
        `<div>Weight: <strong>${Math.round(g.stats.weight)} kg</strong></div>` +
        `<div>PI Score: <strong>${g.stats.pi}</strong></div>`;
      const c = g.compare;
      const fmtD = (v, unit) => `${v >= 0 ? '+' : ''}${v.toFixed(1)} ${unit}`;
      document.getElementById('compareDeltas').innerHTML =
        `HP: ${fmtD(c.hpDelta, 'HP')} · Top: ${fmtD(c.topSpeedDelta, 'km/h')}<br>` +
        `0-100: ${fmtD(c.zeroTo100Delta, 's')} · Handling: ${fmtD(c.handlingDelta, 'pts')}`;

      document.querySelectorAll('.car-card').forEach(card => {
        card.classList.toggle('selected', card.dataset.id === g.selectedId);
      });
    }
  }

  async function loadWorld() {
    worldData = await apiJson('/api/world');
    buildTrackMeshes(worldData);

    const list = document.getElementById('carList');
    const cmpSel = document.getElementById('compareSelect');
    list.innerHTML = '';
    cmpSel.innerHTML = '';
    worldData.catalog.forEach(v => {
      const div = document.createElement('div');
      div.className = 'car-card';
      div.dataset.id = v.id;
      div.innerHTML = `<div><strong>${v.name}</strong><div class="car-sub">${v.class} · ${Math.round(v.hp)} HP</div></div>` +
                      `<div>${v.owned ? 'OWNED' : '$' + v.price.toLocaleString()}</div>`;
      div.onclick = () => postAction({ action: 'garageSelect', vehicleId: v.id });
      list.appendChild(div);

      const opt = document.createElement('option');
      opt.value = v.id; opt.textContent = v.name;
      cmpSel.appendChild(opt);
    });
  }

  // ---- Main Render & 60Hz Loop ----
  let latestState = null;
  let stateFetchInFlight = false;

  async function pollState() {
    if (stateFetchInFlight) return;
    stateFetchInFlight = true;
    try {
      const s = await apiJson('/api/state');
      latestState = s;

      if (s.meshVersion !== loadedMeshVersion) {
        await refreshVehicleMeshes('player', m => { playerMeshes = m; });
        await refreshVehicleMeshes('garage', m => { garageCarMesh = m; });
        if (!remoteMeshes) await refreshVehicleMeshes('remote', m => { remoteMeshes = m; });
      }

      if (s.effects && s.effects.skids) {
        for (const sk of s.effects.skids) {
          skidSegments.push(sk);
          if (skidSegments.length > 220) skidSegments.shift();
        }
      }
      if (s.vehicle && s.vehicle.wheels) {
        s.vehicle.wheels.forEach((w, idx) => {
          if (w.smoke > 5 && smokeParticles.length < 180) {
            smokeParticles.push({
              pos: [s.vehicle.pos[0], s.vehicle.pos[1], 0.35],
              life: 1.0,
              vx: (Math.random() - 0.5) * 2.5,
              vy: (Math.random() - 0.5) * 2.5,
              vz: 1.2 + Math.random() * 1.4
            });
          }
        });
      }

      syncUI(s);
      updateWebAudio(s.audio, s.screen === 'drive');
    } catch (_) {}
    stateFetchInFlight = false;
  }

  function renderFrame() {
    requestAnimationFrame(renderFrame);
    sendInputFrame();
    pollState();

    if (canvas.width !== canvas.clientWidth || canvas.height !== canvas.clientHeight) {
      canvas.width = canvas.clientWidth;
      canvas.height = canvas.clientHeight;
    }
    gl.viewport(0, 0, canvas.width, canvas.height);
    gl.enable(gl.DEPTH_TEST);
    gl.enable(gl.BLEND);
    gl.blendFunc(gl.SRC_ALPHA, gl.ONE_MINUS_SRC_ALPHA);
    gl.clearColor(0.05, 0.08, 0.14, 1.0);
    gl.clear(gl.COLOR_BUFFER_BIT | gl.DEPTH_BUFFER_BIT);

    if (!latestState) return;
    const s = latestState;
    const aspect = canvas.width / Math.max(1, canvas.height);

    let camPosUE, camRotQ, camFov;
    if (s.screen === 'garage') {
      camPosUE = s.garage.camPos;
      camRotQ = s.garage.camRot;
      camFov = s.garage.camFov;
    } else {
      camPosUE = s.camera.pos;
      camRotQ = s.camera.rot;
      camFov = s.camera.fov;
    }

    const camEyeGL = ueToGlPos(camPosUE);
    const camFwdUE = quatRotateVec(camRotQ, [1, 0, 0]);
    const camTargetGL = ueToGlPos([
      camPosUE[0] + camFwdUE[0] * 10,
      camPosUE[1] + camFwdUE[1] * 10,
      camPosUE[2] + camFwdUE[2] * 10
    ]);
    const view = mat4LookAt(camEyeGL, camTargetGL, [0, 1, 0]);
    const proj = mat4Perspective(camFov, aspect, 0.15, 1800.0);
    const viewProj = mat4Mul(proj, view);

    gl.uniformMatrix4fv(uViewProj, false, viewProj);
    gl.uniform3fv(uCamPos, camEyeGL);

    const idMat = new Float32Array([1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1]);

    if (s.screen === 'garage') {
      // Studio floor + turntable
      gl.uniformMatrix4fv(uModel, false, idMat);
      gl.uniform4fv(uColor, [0.10, 0.12, 0.17, 1.0]);
      gl.uniform1f(uMetallic, 0.65); gl.uniform1f(uRoughness, 0.22); gl.uniform1f(uEmissive, 0.0);
      gl.bindVertexArray(floorMesh.vao);
      gl.drawElements(gl.TRIANGLES, floorMesh.count, gl.UNSIGNED_SHORT, 0);

      const tRad = s.garage.turntableYaw * Math.PI / 180;
      const tQuat = [0, 0, Math.sin(tRad * 0.5), Math.cos(tRad * 0.5)];
      const tMat = buildModelMatrixUE([0, 0, 0], tQuat);
      gl.uniformMatrix4fv(uModel, false, tMat);
      gl.uniform4fv(uColor, [0.18, 0.22, 0.28, 1.0]);
      gl.uniform1f(uMetallic, 0.85); gl.uniform1f(uRoughness, 0.18);
      gl.bindVertexArray(turntableMesh.vao);
      gl.drawElements(gl.TRIANGLES, turntableMesh.count, gl.UNSIGNED_SHORT, 0);

      drawVehicle(garageCarMesh, [0, 0, 0.08], tQuat, null, 0, s.appearance, { headLow: true, brake: false });
    } else {
      // Ground plane
      gl.uniformMatrix4fv(uModel, false, idMat);
      gl.uniform4fv(uColor, [0.12, 0.16, 0.13, 1.0]);
      gl.uniform1f(uMetallic, 0.05); gl.uniform1f(uRoughness, 0.9); gl.uniform1f(uEmissive, 0.0);
      gl.bindVertexArray(floorMesh.vao);
      gl.drawElements(gl.TRIANGLES, floorMesh.count, gl.UNSIGNED_SHORT, 0);

      // Asphalt track & barriers
      if (trackAsphaltMesh) {
        gl.uniform4fv(uColor, [0.16, 0.17, 0.20, 1.0]);
        gl.uniform1f(uRoughness, 0.65);
        gl.bindVertexArray(trackAsphaltMesh.vao);
        gl.drawElements(gl.TRIANGLES, trackAsphaltMesh.count, gl.UNSIGNED_SHORT, 0);

        gl.uniform4fv(uColor, [0.75, 0.22, 0.20, 1.0]);
        gl.uniform1f(uEmissive, 0.12);
        gl.bindVertexArray(trackBarrierMesh.vao);
        gl.drawElements(gl.TRIANGLES, trackBarrierMesh.count, gl.UNSIGNED_SHORT, 0);
      }

      // Checkpoints
      for (const cp of cpMeshes) {
        const isNext = Math.hypot(cp.pos[0] - s.hud.nextCP[0], cp.pos[1] - s.hud.nextCP[1]) < 2.0;
        const cpMat = buildModelMatrixUE([cp.pos[0], cp.pos[1], 1.5], [0, 0, 0, 1]);
        // Scale marker box
        cpMat[0] *= 2.0; cpMat[5] *= 3.0; cpMat[10] *= 2.0;
        gl.uniformMatrix4fv(uModel, false, cpMat);
        gl.uniform4fv(uColor, isNext ? [1.0, 0.85, 0.1, 0.65] : [0.1, 0.6, 0.9, 0.25]);
        gl.uniform1f(uEmissive, isNext ? 0.9 : 0.2);
        gl.bindVertexArray(unitBoxMesh.vao);
        gl.drawElements(gl.TRIANGLES, unitBoxMesh.count, gl.UNSIGNED_SHORT, 0);
      }

      // Skidmarks
      for (const sk of skidSegments) {
        const m = buildModelMatrixUE([(sk.s[0]+sk.e[0])*0.5, (sk.s[1]+sk.e[1])*0.5, 0.03], [0,0,0,1]);
        m[0] *= 0.4; m[5] *= 0.04; m[10] *= 0.6;
        gl.uniformMatrix4fv(uModel, false, m);
        gl.uniform4fv(uColor, [0.04, 0.04, 0.05, sk.o]);
        gl.uniform1f(uEmissive, 0.0);
        gl.bindVertexArray(unitBoxMesh.vao);
        gl.drawElements(gl.TRIANGLES, unitBoxMesh.count, gl.UNSIGNED_SHORT, 0);
      }

      // Drift smoke particles
      for (let i = smokeParticles.length - 1; i >= 0; i--) {
        const pt = smokeParticles[i];
        pt.life -= 0.035;
        pt.pos[0] += pt.vx * 0.016; pt.pos[1] += pt.vy * 0.016; pt.pos[2] += pt.vz * 0.016;
        if (pt.life <= 0) { smokeParticles.splice(i, 1); continue; }
        const m = buildModelMatrixUE(pt.pos, [0, 0, 0, 1]);
        const sz = (1.4 - pt.life) * 1.4;
        m[0] *= sz; m[5] *= sz; m[10] *= sz;
        gl.uniformMatrix4fv(uModel, false, m);
        gl.uniform4fv(uColor, [0.85, 0.88, 0.92, pt.life * 0.45]);
        gl.uniform1f(uEmissive, 0.0);
        gl.bindVertexArray(unitBoxMesh.vao);
        gl.drawElements(gl.TRIANGLES, unitBoxMesh.count, gl.UNSIGNED_SHORT, 0);
      }

      // Remote interpolated multiplayer opponent
      const remoteApp = {
        paint: [0.95, 0.28, 0.15, 1.0], metallic: 0.75, roughness: 0.18,
        rimColor: [0.8, 0.8, 0.82, 1.0], neonOn: false, neonColor: [0,0,0,1], tint: 0.4, caliper: [0.9,0.2,0.2]
      };
      drawVehicle(remoteMeshes, s.remote.pos, s.remote.rot, s.remote.wheels, 0, remoteApp, { headLow: true, brake: false });

      // Player car
      drawVehicle(playerMeshes, s.vehicle.pos, s.vehicle.rot, s.vehicle.wheels, s.vehicle.steerWheelDeg, s.appearance, s.vehicle.lighting);

      // Nitro exhaust flames
      if (s.effects.nitroInt > 0.05 && playerMeshes && playerMeshes.meta.exhaustTips) {
        for (const tip of playerMeshes.meta.exhaustTips) {
          const offset = quatRotateVec(s.vehicle.rot, [tip[0] - s.effects.nitroLen * 0.5, tip[1], tip[2]]);
          const fPos = [s.vehicle.pos[0] + offset[0], s.vehicle.pos[1] + offset[1], s.vehicle.pos[2] + offset[2]];
          const fm = buildModelMatrixUE(fPos, s.vehicle.rot);
          fm[0] *= 0.18; fm[5] *= 0.18; fm[10] *= s.effects.nitroLen;
          gl.uniformMatrix4fv(uModel, false, fm);
          gl.uniform4fv(uColor, [0.25, 0.75, 1.0, 0.85]);
          gl.uniform1f(uEmissive, 2.2);
          gl.bindVertexArray(unitBoxMesh.vao);
          gl.drawElements(gl.TRIANGLES, unitBoxMesh.count, gl.UNSIGNED_SHORT, 0);
        }
      }
    }
  }

  loadWorld().then(() => requestAnimationFrame(renderFrame));
})();
