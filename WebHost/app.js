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
  const gl = canvas.getContext('webgl2', { antialias: true, powerPreference: 'high-performance' });
  if (!gl) {
    alert('WebGL2 is required to view the 3D showroom and test track.');
    return;
  }

  const weatherCanvas = document.getElementById('weatherCanvas');
  const wCtx = weatherCanvas.getContext('2d');

  // ---- Matrix & Quaternion Math ----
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
        o[c * 4 + r] = a[r]*b[c*4] + a[4+r]*b[c*4+1] + a[8+r]*b[c*4+2] + a[12+r]*b[c*4+3];
      }
    }
    return o;
  }
  function ueToGlPos(p) { return [p[1], p[2], -p[0]]; }
  function quatRotateVec(q, v) {
    const qx = q[0], qy = q[1], qz = q[2], qw = q[3];
    const tx = 2 * (qy * v[2] - qz * v[1]);
    const ty = 2 * (qz * v[0] - qx * v[2]);
    const tz = 2 * (qx * v[1] - qy * v[0]);
    return [v[0] + qw * tx + (qy * tz - qz * ty), v[1] + qw * ty + (qz * tx - qx * tz), v[2] + qw * tz + (qx * ty - qy * tx)];
  }
  function quatMul(a, b) {
    return [
      a[3]*b[0] + a[0]*b[3] + a[1]*b[2] - a[2]*b[1],
      a[3]*b[1] - a[0]*b[2] + a[1]*b[3] + a[2]*b[0],
      a[3]*b[2] + a[0]*b[1] - a[1]*b[0] + a[2]*b[3],
      a[3]*b[3] - a[0]*b[0] - a[1]*b[1] - a[2]*b[2]
    ];
  }
  function mat4LookAt(eye, target, up) {
    let zx = eye[0] - target[0], zy = eye[1] - target[1], zz = eye[2] - target[2];
    let zLen = Math.hypot(zx, zy, zz) || 1;
    zx /= zLen; zy /= zLen; zz /= zLen;
    let xx = up[1] * zz - up[2] * zy, xy = up[2] * zx - up[0] * zz, xz = up[0] * zy - up[1] * zx;
    let xLen = Math.hypot(xx, xy, xz) || 1;
    xx /= xLen; xy /= xLen; xz /= xLen;
    const yx = zy * xz - zz * xy, yy = zz * xx - zx * xz, yz = zx * xy - zy * xx;
    return new Float32Array([
      xx, yx, zx, 0, xy, yy, zy, 0, xz, yz, zz, 0,
      -(xx*eye[0] + xy*eye[1] + xz*eye[2]),
      -(yx*eye[0] + yy*eye[1] + yz*eye[2]),
      -(zx*eye[0] + zy*eye[1] + zz*eye[2]), 1
    ]);
  }
  function buildModelMatrixUE(posUE, rotQuatUE) {
    const fwd = quatRotateVec(rotQuatUE, [1, 0, 0]);
    const right = quatRotateVec(rotQuatUE, [0, 1, 0]);
    const up = quatRotateVec(rotQuatUE, [0, 0, 1]);
    const gX = ueToGlPos(right), gY = ueToGlPos(up), gZ = ueToGlPos([-fwd[0], -fwd[1], -fwd[2]]), gP = ueToGlPos(posUE);
    return new Float32Array([gX[0],gX[1],gX[2],0, gY[0],gY[1],gY[2],0, gZ[0],gZ[1],gZ[2],0, gP[0],gP[1],gP[2],1]);
  }

  // ---- Upgraded Atmospheric PBR Shader (Sky, Fog, Wet Specular, Rim Light) ----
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
  uniform vec3 uSunDir;
  uniform vec3 uSkyColor;
  uniform vec3 uHorizonColor;
  uniform float uMetallic;
  uniform float uRoughness;
  uniform float uEmissive;
  uniform float uFogDensity;
  uniform float uAmbient;
  out vec4 outColor;
  void main() {
    vec3 N = normalize(vNormal);
    vec3 V = normalize(uCamPos - vWorldPos);
    vec3 L1 = normalize(uSunDir);
    vec3 L2 = normalize(vec3(-uSunDir.x, 0.5, -uSunDir.z));
    float diff = max(dot(N, L1), 0.0) * 0.90 + max(dot(N, L2), 0.0) * 0.30 + uAmbient;
    vec3 H = normalize(L1 + V);
    float shininess = mix(180.0, 14.0, uRoughness);
    float spec = pow(max(dot(N, H), 0.0), shininess) * mix(0.28, 1.45, uMetallic);
    float fresnel = pow(1.0 - max(dot(N, V), 0.0), 3.2) * (0.28 + 0.58 * uMetallic);
    vec3 envReflect = mix(uHorizonColor, uSkyColor, clamp(N.y * 0.5 + 0.5, 0.0, 1.0));
    vec3 col = uColor.rgb * diff + vec3(1.0, 0.97, 0.92) * spec + envReflect * fresnel * (1.0 - uRoughness * 0.65);
    col += uColor.rgb * uEmissive;
    float dist = length(uCamPos - vWorldPos);
    float fog = 1.0 - exp(-dist * uFogDensity);
    col = mix(col, uHorizonColor, clamp(fog, 0.0, 0.92));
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
  const uSunDir = gl.getUniformLocation(prog, 'uSunDir');
  const uSkyColor = gl.getUniformLocation(prog, 'uSkyColor');
  const uHorizonColor = gl.getUniformLocation(prog, 'uHorizonColor');
  const uMetallic = gl.getUniformLocation(prog, 'uMetallic');
  const uRoughness = gl.getUniformLocation(prog, 'uRoughness');
  const uEmissive = gl.getUniformLocation(prog, 'uEmissive');
  const uFogDensity = gl.getUniformLocation(prog, 'uFogDensity');
  const uAmbient = gl.getUniformLocation(prog, 'uAmbient');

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
    const x0 = cx-hx, x1 = cx+hx, y0 = cy-hy, y1 = cy+hy, z0 = cz-hz, z1 = cz+hz;
    const verts = [], norms = [], tris = [];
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
    return uploadMesh({ verts, norms, tris, section: 0 });
  }

  const unitBoxMesh = makeBoxMesh(0, 0, 0, 0.5, 0.5, 0.5);
  const floorMesh = makeBoxMesh(0, 0, -0.05, 950, 950, 0.05);
  const shadowMesh = makeBoxMesh(0, 0, 0.02, 2.25, 0.96, 0.005);
  const turntableMesh = makeBoxMesh(0, 0, -0.04, 3.0, 3.0, 0.04);

  // ---- World / Track + Curbs + Stripes + Open-World Scenery ----
  let worldData = null;
  let trackAsphaltMesh = null, trackDashesMesh = null, trackCurbRedMesh = null, trackCurbWhiteMesh = null, trackBarrierMesh = null;
  let worldExtraRoadsMesh = null, sceneryTowers = [], cpMeshes = [];
  let playerMeshes = null, remoteMeshes = null, garageCarMesh = null, loadedMeshVersion = -1;
  const skidSegments = [], smokeParticles = [], rainDrops = [];

  for (let i = 0; i < 220; i++) rainDrops.push({ x: Math.random(), y: Math.random(), l: 10 + Math.random() * 14, s: 0.7 + Math.random() * 0.6 });

  function buildTrackMeshes(world) {
    const pts = world.centerline;
    const hw = world.trackHalfWidth;
    const verts = [], norms = [], tris = [];
    const dVerts = [], dNorms = [], dTris = [];
    const crVerts = [], crNorms = [], crTris = [];
    const cwVerts = [], cwNorms = [], cwTris = [];
    const bVerts = [], bNorms = [], bTris = [];

    const pushSeg = (vA, nA, tA, a0, a1, a2, a3, norm) => {
      const b = vA.length / 3;
      vA.push(...a0, ...a1, ...a2, ...a3);
      for (let k = 0; k < 4; k++) nA.push(...norm);
      tA.push(b, b+1, b+2, b, b+2, b+3);
    };

    for (let i = 0; i < pts.length; i++) {
      const p0 = pts[i], p1 = pts[(i + 1) % pts.length];
      const dx = p1[0] - p0[0], dy = p1[1] - p0[1];
      const len = Math.hypot(dx, dy) || 1;
      const rx = -dy / len, ry = dx / len;

      // Asphalt ribbon
      pushSeg(verts, norms, tris,
        [p0[0] - rx*hw, p0[1] - ry*hw, 0.015], [p0[0] + rx*hw, p0[1] + ry*hw, 0.015],
        [p1[0] + rx*hw, p1[1] + ry*hw, 0.015], [p1[0] - rx*hw, p1[1] - ry*hw, 0.015], [0,0,1]);

      // Alternating FIA Red/White Curbs on both edges
      const cw = 1.3;
      const isRed = i % 2 === 0;
      const cv = isRed ? crVerts : cwVerts, cn = isRed ? crNorms : cwNorms, ct = isRed ? crTris : cwTris;
      for (const s of [-1, 1]) {
        pushSeg(cv, cn, ct,
          [p0[0] + rx*hw*s, p0[1] + ry*hw*s, 0.025], [p0[0] + rx*(hw+cw)*s, p0[1] + ry*(hw+cw)*s, 0.03],
          [p1[0] + rx*(hw+cw)*s, p1[1] + ry*(hw+cw)*s, 0.03], [p1[0] + rx*hw*s, p1[1] + ry*hw*s, 0.025], [0,0,1]);
      }

      // Dashed centerline markings
      if (i % 2 === 0) {
        pushSeg(dVerts, dNorms, dTris,
          [p0[0] - rx*0.18, p0[1] - ry*0.18, 0.028], [p0[0] + rx*0.18, p0[1] + ry*0.18, 0.028],
          [p1[0] + rx*0.18, p1[1] + ry*0.18, 0.028], [p1[0] - rx*0.18, p1[1] - ry*0.18, 0.028], [0,0,1]);
      }

      // Guardrails
      const bw = hw + 5.2;
      for (const side of [-1, 1]) {
        pushSeg(bVerts, bNorms, bTris,
          [p0[0] + rx*bw*side, p0[1] + ry*bw*side, 0], [p0[0] + rx*bw*side, p0[1] + ry*bw*side, 0.95],
          [p1[0] + rx*bw*side, p1[1] + ry*bw*side, 0.95], [p1[0] + rx*bw*side, p1[1] + ry*bw*side, 0], [-rx*side, -ry*side, 0]);
      }
    }

    trackAsphaltMesh = uploadMesh({ verts, norms, tris, section: 0 });
    trackDashesMesh = uploadMesh({ verts: dVerts, norms: dNorms, tris: dTris, section: 0 });
    trackCurbRedMesh = uploadMesh({ verts: crVerts, norms: crNorms, tris: crTris, section: 0 });
    trackCurbWhiteMesh = uploadMesh({ verts: cwVerts, norms: cwNorms, tris: cwTris, section: 0 });
    trackBarrierMesh = uploadMesh({ verts: bVerts, norms: bNorms, tris: bTris, section: 0 });

    // Open-world extra highways
    const rVerts = [], rNorms = [], rTris = [];
    const extraRoads = (world.worldRoads || []).slice(1);
    for (const road of extraRoads) {
      for (let i = 0; i + 1 < road.length; i++) {
        const p0 = road[i], p1 = road[i+1];
        const dx = p1[0]-p0[0], dy = p1[1]-p0[1], len = Math.hypot(dx,dy) || 1;
        const rx = -dy/len, ry = dx/len;
        pushSeg(rVerts, rNorms, rTris,
          [p0[0]-rx*8, p0[1]-ry*8, 0.012], [p0[0]+rx*8, p0[1]+ry*8, 0.012],
          [p1[0]+rx*8, p1[1]+ry*8, 0.012], [p1[0]-rx*8, p1[1]-ry*8, 0.012], [0,0,1]);
      }
    }
    if (rVerts.length > 0) worldExtraRoadsMesh = uploadMesh({ verts: rVerts, norms: rNorms, tris: rTris, section: 0 });

    // Downtown skyline + light towers around world
    sceneryTowers = [];
    for (let i = 0; i < 36; i++) {
      const ang = (i / 36) * Math.PI * 2;
      const dist = 330 + (i % 4) * 55;
      const h = 22 + ((i * 19) % 58);
      sceneryTowers.push({ x: Math.sin(ang) * dist, y: 175 - Math.cos(ang) * dist * 0.72, w: 14 + (i % 3) * 6, h });
    }
    cpMeshes = world.checkpoints || [];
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
    // Soft ground contact shadow under car
    const shMat = buildModelMatrixUE([posUE[0], posUE[1], 0.025], rotQuatUE);
    gl.uniformMatrix4fv(uModel, false, shMat);
    gl.uniform4fv(uColor, [0.02, 0.03, 0.05, 0.55]);
    gl.uniform1f(uMetallic, 0.0); gl.uniform1f(uRoughness, 1.0); gl.uniform1f(uEmissive, 0.0);
    gl.bindVertexArray(shadowMesh.vao);
    gl.drawElements(gl.TRIANGLES, shadowMesh.count, gl.UNSIGNED_SHORT, 0);

    const carMat = buildModelMatrixUE(posUE, rotQuatUE);
    for (const sec of meshSet.chassis) {
      let col = [0.5,0.5,0.55,1], met = 0.4, rough = 0.4, em = 0.0;
      switch (sec.section) {
        case 0: col = app.paint; met = app.metallic; rough = app.roughness; break;
        case 1: col = [0.05, 0.09, 0.15, 0.38 + app.tint * 0.58]; met = 0.95; rough = 0.04; break;
        case 2: col = [0.11, 0.12, 0.14, 1.0]; met = 0.2; rough = 0.7; break;
        case 4: col = [0.18, 0.18, 0.22, 1.0]; met = 0.1; rough = 0.85; break;
        case 5: case 6: col = [0.08, 0.09, 0.11, 1.0]; met = 0.55; rough = 0.28; break;
        case 7: col = [0.80, 0.82, 0.86, 1.0]; met = 0.95; rough = 0.10; break;
        case 8:
          col = lighting && lighting.headLow ? [1.0, 0.98, 0.88, 1.0] : [0.8, 0.86, 0.92, 1.0];
          em = lighting && lighting.headHigh ? 2.1 : (lighting && lighting.headLow ? 1.2 : 0.15);
          break;
        case 9:
          col = [0.96, 0.06, 0.08, 1.0];
          em = lighting && lighting.brake ? 2.2 : 0.45;
          break;
        case 10:
          col = [1.0, 0.58, 0.05, 1.0];
          em = (lighting && (lighting.leftBlink || lighting.rightBlink)) ? 1.8 : 0.1;
          break;
        case 11:
          col = app.neonColor;
          em = app.neonOn ? 1.8 : 0.0;
          break;
      }
      gl.uniformMatrix4fv(uModel, false, carMat);
      gl.uniform4fv(uColor, col);
      gl.uniform1f(uMetallic, met); gl.uniform1f(uRoughness, rough); gl.uniform1f(uEmissive, em);
      gl.bindVertexArray(sec.vao);
      gl.drawElements(gl.TRIANGLES, sec.count, gl.UNSIGNED_SHORT, 0);
    }

    const piv = meshSet.meta.steeringWheelPivot;
    const rad = -steerWheelDeg * Math.PI / 180;
    const qSteer = [Math.sin(rad*0.5), 0, 0, Math.cos(rad*0.5)];
    const worldPiv = quatRotateVec(rotQuatUE, piv);
    const swMat = buildModelMatrixUE([posUE[0]+worldPiv[0], posUE[1]+worldPiv[1], posUE[2]+worldPiv[2]], quatMul(rotQuatUE, qSteer));
    gl.uniformMatrix4fv(uModel, false, swMat);
    gl.uniform4fv(uColor, [0.16,0.16,0.18,1]); gl.uniform1f(uMetallic, 0.3); gl.uniform1f(uRoughness, 0.5); gl.uniform1f(uEmissive, 0);
    gl.bindVertexArray(meshSet.steeringWheel.vao);
    gl.drawElements(gl.TRIANGLES, meshSet.steeringWheel.count, gl.UNSIGNED_SHORT, 0);

    const m = meshSet.meta;
    const frontX = m.wheelbase * (1.0 - m.frontWeightBias), rearX = -m.wheelbase * m.frontWeightBias, halfT = m.trackWidth * 0.5;
    const localWheels = [[frontX,-halfT,m.tireRadius],[frontX,halfT,m.tireRadius],[rearX,-halfT,m.tireRadius],[rearX,halfT,m.tireRadius]];
    for (let w = 0; w < 4; w++) {
      const ws = wheelStates ? wheelStates[w] : { steer: 0, spin: 0, susp: 0, brakeGlow: 0 };
      const wpOff = quatRotateVec(rotQuatUE, [localWheels[w][0], localWheels[w][1], localWheels[w][2] + (ws.susp || 0)]);
      const steerR = (ws.steer || 0) * Math.PI / 180, spinR = -(ws.spin || 0);
      const wRot = quatMul(rotQuatUE, quatMul([0,0,Math.sin(steerR*0.5),Math.cos(steerR*0.5)], [0,Math.sin(spinR*0.5),0,Math.cos(spinR*0.5)]));
      const wMat = buildModelMatrixUE([posUE[0]+wpOff[0], posUE[1]+wpOff[1], posUE[2]+wpOff[2]], wRot);
      for (const part of meshSet.wheels[w]) {
        let col = [0.09,0.09,0.10,1], met = 0.12, rough = 0.85, em = 0;
        if (part.section === 13) { col = app.rimColor; met = 0.92; rough = 0.16; }
        else if (part.section === 14) {
          const g = ws.brakeGlow || 0;
          col = [app.caliper[0]+g*0.8, app.caliper[1]+g*0.25, app.caliper[2], 1];
          em = g * 1.4; met = 0.7; rough = 0.3;
        }
        gl.uniformMatrix4fv(uModel, false, wMat);
        gl.uniform4fv(uColor, col); gl.uniform1f(uMetallic, met); gl.uniform1f(uRoughness, rough); gl.uniform1f(uEmissive, em);
        gl.bindVertexArray(part.vao);
        gl.drawElements(gl.TRIANGLES, part.count, gl.UNSIGNED_SHORT, 0);
      }
    }
  }

  // ---- Web Audio Synthesizer ----
  let audioCtx = null, engineOsc = null, engineSub = null, engineGain = null, turboOsc = null, turboGain = null;
  let noiseGain = null, screechOsc = null, screechGain = null, audioEnabled = false;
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
    if (!audioEnabled && engineGain) { engineGain.gain.value = 0; turboGain.gain.value = 0; screechGain.gain.value = 0; noiseGain.gain.value = 0; }
    document.getElementById('btnAudioToggle').textContent = audioEnabled ? 'AUDIO: ON' : 'AUDIO: OFF';
    document.getElementById('btnAudioToggle').classList.toggle('active', audioEnabled);
  }
  function updateWebAudio(a, isDrive) {
    if (!audioEnabled || !audioCtx || !isDrive) {
      if (engineGain) { engineGain.gain.value = 0; turboGain.gain.value = 0; screechGain.gain.value = 0; noiseGain.gain.value = 0; }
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

  // ---- Input, Modals & Controls ----
  const keys = {};
  const touchState = { left: false, right: false, gas: false, brake: false, handbrake: false, nitro: false };
  let lookYaw = 0, lookPitch = 0, isDragging = false, lastMouseX = 0, lastMouseY = 0, currentScreen = 'drive';

  const postAction = async payload => apiJson('/api/action', {
    method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify(payload)
  });

  function toggleModal(id, force) {
    const el = document.getElementById(id);
    if (typeof force === 'boolean') el.classList.toggle('hidden', !force);
    else el.classList.toggle('hidden');
  }

  window.addEventListener('keydown', e => {
    if (keys[e.code]) return;
    keys[e.code] = true;
    if (e.code === 'KeyM') toggleModal('worldMapModal');
    if (e.code === 'Escape') { toggleModal('worldMapModal', false); toggleModal('raceModesModal', false); }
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
    const dx = e.clientX - lastMouseX, dy = e.clientY - lastMouseY;
    lastMouseX = e.clientX; lastMouseY = e.clientY;
    if (currentScreen === 'garage') postAction({ action: 'garageOrbit', dy: dx * 0.45, dp: dy * 0.35 });
    else {
      lookYaw = Math.max(-120, Math.min(120, lookYaw + dx * 0.35));
      lookPitch = Math.max(-25, Math.min(35, lookPitch - dy * 0.25));
    }
  });
  canvas.addEventListener('wheel', e => {
    if (currentScreen === 'garage') postAction({ action: 'garageZoom', dz: e.deltaY * 0.005 });
  });

  document.querySelectorAll('.touch-btn').forEach(btn => {
    const act = btn.dataset.action;
    btn.addEventListener('pointerdown', e => { e.preventDefault(); touchState[act] = true; });
    btn.addEventListener('pointerup', () => touchState[act] = false);
    btn.addEventListener('pointerleave', () => touchState[act] = false);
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
      method: 'POST', headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ throttle, brake, steer, handbrake, nitro, lookYaw, lookPitch })
    }).catch(() => {});
  }

  // ---- Top Bar, Race Modes, World Map & Garage Buttons ----
  document.getElementById('btnModeDrive').onclick = () => postAction({ action: 'switchScreen', screen: 'drive' });
  document.getElementById('btnModeGarage').onclick = () => postAction({ action: 'switchScreen', screen: 'garage' });
  document.getElementById('btnRaceModes').onclick = () => toggleModal('raceModesModal', true);
  document.getElementById('btnCloseModes').onclick = () => toggleModal('raceModesModal', false);
  document.getElementById('btnWorldMap').onclick = () => toggleModal('worldMapModal', true);
  document.getElementById('minimapPanel').onclick = () => toggleModal('worldMapModal', true);
  document.getElementById('btnCloseMap').onclick = () => toggleModal('worldMapModal', false);
  document.getElementById('weatherSelect').onchange = e => postAction({ action: 'setWeather', weather: e.target.value });
  document.getElementById('timeSelect').onchange = e => postAction({ action: 'setTimeOfDay', hour: parseFloat(e.target.value) });
  document.getElementById('btnAudioToggle').onclick = toggleAudio;
  document.getElementById('btnTouchToggle').onclick = () => document.getElementById('touchOverlay').classList.toggle('hidden');
  document.getElementById('btnCamCycle').onclick = () => postAction({ action: 'cycleCamera' });

  document.querySelectorAll('.mode-card').forEach(mc => {
    mc.onclick = () => {
      postAction({ action: 'setRaceMode', mode: mc.dataset.mode });
      toggleModal('raceModesModal', false);
    };
  });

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

  let autoRotate = true, interiorView = false;
  document.getElementById('btnAddCredits').onclick = () => postAction({ action: 'garageAddCredits' });
  document.getElementById('btnAutoRotate').onclick = () => {
    autoRotate = !autoRotate; postAction({ action: 'garageTurntable', auto: autoRotate });
    document.getElementById('btnAutoRotate').classList.toggle('active', autoRotate);
  };
  document.getElementById('btnInteriorView').onclick = () => {
    interiorView = !interiorView; postAction({ action: 'garageInterior', enter: interiorView });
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

  const hexToRgb = hex => [parseInt(hex.slice(1,3),16)/255, parseInt(hex.slice(3,5),16)/255, parseInt(hex.slice(5,7),16)/255];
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
  ['bodyKitSelect','spoilerSelect','rimSelect','tireSelect','exhaustSelect'].forEach((id, idx) => {
    const kinds = ['bodyKit','spoiler','rim','tire','exhaust'];
    document.getElementById(id).onchange = e => pushPart(kinds[idx], e.target.value);
  });
  document.querySelectorAll('#tabUpgrades select').forEach(sel => { sel.onchange = e => pushPart(sel.dataset.part, e.target.value); });
  const pushNeon = () => {
    const [r, g, b] = hexToRgb(document.getElementById('neonPicker').value);
    postAction({ action: 'garageNeon', enabled: document.getElementById('neonCheck').checked, r, g, b });
  };
  document.getElementById('neonCheck').onchange = pushNeon;
  document.getElementById('neonPicker').oninput = pushNeon;
  document.getElementById('tintRange').oninput = e => postAction({ action: 'garageTint', tint: parseFloat(e.target.value) });
  const pushTune = () => {
    const ride = parseFloat(document.getElementById('tuneRide').value), camber = parseFloat(document.getElementById('tuneCamber').value);
    const fd = parseFloat(document.getElementById('tuneFinalDrive').value), bb = parseFloat(document.getElementById('tuneBrakeBias').value), dl = parseFloat(document.getElementById('tuneDiffLock').value);
    document.getElementById('lblRide').textContent = ride.toFixed(0);
    document.getElementById('lblCamber').textContent = camber.toFixed(1);
    document.getElementById('lblFinalDrive').textContent = fd.toFixed(2);
    document.getElementById('lblBrakeBias').textContent = Math.round(bb * 100);
    document.getElementById('lblDiffLock').textContent = Math.round(dl * 100);
    postAction({ action: 'garageTune', rideHeightMm: ride, camber, finalDrive: fd, brakeBias: bb, diffLock: dl });
  };
  ['tuneRide','tuneCamber','tuneFinalDrive','tuneBrakeBias','tuneDiffLock'].forEach(id => { document.getElementById(id).oninput = pushTune; });

  // ---- Mini-map & Full Interactive World Map Renderers ----
  const mmCanvas = document.getElementById('minimapCanvas'), mmCtx = mmCanvas.getContext('2d');
  const wmCanvas = document.getElementById('worldMapCanvas'), wmCtx = wmCanvas.getContext('2d');

  function drawMiniMap(s) {
    if (!worldData) return;
    const W = mmCanvas.width, H = mmCanvas.height;
    mmCtx.clearRect(0, 0, W, H);
    const toMM = p => [W * 0.5 + (p[0] / 370) * (W * 0.44), H * 0.84 - (p[1] / 370) * (H * 0.70)];

    mmCtx.strokeStyle = 'rgba(120, 175, 240, 0.45)';
    mmCtx.lineWidth = 4;
    mmCtx.beginPath();
    worldData.centerline.forEach((p, idx) => { const [x,y] = toMM(p); if (idx===0) mmCtx.moveTo(x,y); else mmCtx.lineTo(x,y); });
    mmCtx.closePath(); mmCtx.stroke();

    const [cx, cy] = toMM(s.hud.nextCP);
    mmCtx.fillStyle = '#ffd740'; mmCtx.beginPath(); mmCtx.arc(cx, cy, 4.5, 0, Math.PI*2); mmCtx.fill();

    (s.opponents || [s.remote]).forEach(op => {
      const [rx, ry] = toMM(op.pos);
      mmCtx.fillStyle = '#ff5252'; mmCtx.beginPath(); mmCtx.arc(rx, ry, 3.8, 0, Math.PI*2); mmCtx.fill();
    });

    const [px, py] = toMM(s.vehicle.pos);
    mmCtx.fillStyle = '#00e5ff'; mmCtx.beginPath(); mmCtx.arc(px, py, 5.5, 0, Math.PI*2); mmCtx.fill();
  }

  function drawWorldMap(s) {
    if (!worldData || document.getElementById('worldMapModal').classList.contains('hidden')) return;
    const W = wmCanvas.width, H = wmCanvas.height;
    wmCtx.fillStyle = '#070e1c'; wmCtx.fillRect(0, 0, W, H);

    // Coordinate grid
    wmCtx.strokeStyle = 'rgba(56, 189, 248, 0.08)'; wmCtx.lineWidth = 1;
    for (let x = 0; x < W; x += 40) { wmCtx.beginPath(); wmCtx.moveTo(x,0); wmCtx.lineTo(x,H); wmCtx.stroke(); }
    for (let y = 0; y < H; y += 40) { wmCtx.beginPath(); wmCtx.moveTo(0,y); wmCtx.lineTo(W,y); wmCtx.stroke(); }

    const toWM = p => [W * 0.5 + (p[0] / 390) * (W * 0.44), H * 0.80 - (p[1] / 420) * (H * 0.65)];

    // World roads
    const roads = worldData.worldRoads || [worldData.centerline];
    roads.forEach((road, idx) => {
      wmCtx.strokeStyle = idx === 0 ? '#38bdf8' : '#475569';
      wmCtx.lineWidth = idx === 0 ? 7 : 4;
      wmCtx.beginPath();
      road.forEach((p, i) => { const [x,y] = toWM(p); if (i===0) wmCtx.moveTo(x,y); else wmCtx.lineTo(x,y); });
      if (idx === 0) wmCtx.closePath();
      wmCtx.stroke();
    });

    // Regions
    (worldData.regions || []).forEach(r => {
      const [x, y] = toWM(r.pos);
      wmCtx.fillStyle = '#ffd54f'; wmCtx.beginPath(); wmCtx.arc(x, y, 7, 0, Math.PI*2); wmCtx.fill();
      wmCtx.fillStyle = '#f8fafc'; wmCtx.font = 'bold 12px sans-serif';
      wmCtx.fillText(r.name, x + 11, y + 4);
    });

    // GPS target
    if (s.gpsTarget) {
      const [gx, gy] = toWM(s.gpsTarget);
      wmCtx.strokeStyle = '#00e676'; wmCtx.lineWidth = 2;
      wmCtx.beginPath(); wmCtx.arc(gx, gy, 11, 0, Math.PI*2); wmCtx.stroke();
    }

    // Opponents & Player
    (s.opponents || [s.remote]).forEach(op => {
      const [rx, ry] = toWM(op.pos);
      wmCtx.fillStyle = '#ff5252'; wmCtx.beginPath(); wmCtx.arc(rx, ry, 5, 0, Math.PI*2); wmCtx.fill();
    });
    const [px, py] = toWM(s.vehicle.pos);
    wmCtx.fillStyle = '#00e5ff'; wmCtx.beginPath(); wmCtx.arc(px, py, 7, 0, Math.PI*2); wmCtx.fill();
  }

  wmCanvas.addEventListener('click', e => {
    const rect = wmCanvas.getBoundingClientRect();
    const cx = ((e.clientX - rect.left) / rect.width) * wmCanvas.width;
    const cy = ((e.clientY - rect.top) / rect.height) * wmCanvas.height;
    const wx = ((cx - wmCanvas.width * 0.5) / (wmCanvas.width * 0.44)) * 390;
    const wy = ((wmCanvas.height * 0.80 - cy) / (wmCanvas.height * 0.65)) * 420;
    postAction({ action: 'setGps', pos: [wx, wy, 0] });
  });

  // ---- HUD & Garage UI Sync ----
  const camNames = ['CHASE', 'COCKPIT', 'HOOD', 'BUMPER', 'CINEMATIC'];
  const modeLabels = { circuit: 'CIRCUIT RACE', sprint: 'SPRINT RACE', drift: 'DRIFT CHALLENGE', timetrial: 'TIME TRIAL', freeroam: 'OPEN WORLD' };

  function syncUI(s) {
    currentScreen = s.screen;
    document.getElementById('btnModeDrive').classList.toggle('active', s.screen === 'drive');
    document.getElementById('btnModeGarage').classList.toggle('active', s.screen === 'garage');
    document.getElementById('driveHud').classList.toggle('hidden', s.screen !== 'drive');
    document.getElementById('garageUi').classList.toggle('hidden', s.screen !== 'garage');
    document.getElementById('activeCarName').textContent = s.vehicle.name;
    document.getElementById('activeModeBadge').textContent = modeLabels[s.raceMode] || 'CIRCUIT RACE';
    document.getElementById('btnCamCycle').textContent = 'CAM: ' + (camNames[s.camera.mode] || 'CHASE') + ' [C]';

    if (s.screen === 'drive') {
      document.getElementById('hudSpeed').textContent = s.hud.speed;
      document.getElementById('hudSpeedUnit').textContent = s.hud.unit;
      document.getElementById('hudGear').textContent = s.hud.gear;
      document.getElementById('hudTransBadge').textContent = s.hud.trans;
      document.getElementById('btnTransMode').textContent = s.hud.trans + ' [T]';
      document.getElementById('hudGearBox').classList.toggle('shift-warn', s.hud.shiftLight);
      document.getElementById('hudRpmBar').style.width = Math.round(s.hud.rpmNorm * 100) + '%';
      document.getElementById('rpmArcPath').style.strokeDashoffset = (276 - Math.round(s.hud.rpmNorm * 276)).toString();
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

      const ops = s.opponents || [];
      document.getElementById('standingsMini').innerHTML =
        `<div><span>1. You (${s.vehicle.name})</span><span>${Math.round(s.vehicle.speedKmh)} km/h</span></div>` +
        ops.slice(0, 3).map((o, i) => `<div><span>${i+2}. ${o.name}</span><span>${Math.round(o.speedKmh)} km/h</span></div>`).join('');

      document.getElementById('btnABS').classList.toggle('active', s.vehicle.absOn);
      document.getElementById('btnTCS').classList.toggle('active', s.vehicle.tcsOn);
      document.getElementById('btnLights').classList.toggle('active', s.vehicle.lighting.headLow);
      document.getElementById('pillABS').classList.toggle('lit', s.vehicle.wheels.some(w => w.abs));
      document.getElementById('pillTCS').classList.toggle('lit', s.vehicle.wheels.some(w => w.tcs));
      document.getElementById('pillDrift').classList.toggle('drift', s.vehicle.drifting);
      document.getElementById('pillDmg').textContent = Math.round(s.vehicle.integrity * 100) + '%';
      document.getElementById('speedLinesOverlay').style.opacity = (s.effects.speedLines * 0.85).toFixed(2);
      drawMiniMap(s);
      drawWorldMap(s);
    } else {
      const g = s.garage;
      document.getElementById('garageCredits').textContent = '$' + g.credits.toLocaleString();
      document.getElementById('btnBuyCar').textContent = g.owned ? 'OWNED' : 'PURCHASE CAR';
      document.getElementById('btnBuyCar').disabled = g.owned;
      document.getElementById('garageStats').innerHTML =
        `<div>Power: <strong>${Math.round(g.stats.hp)} HP</strong></div><div>Torque: <strong>${Math.round(g.stats.torque)} Nm</strong></div>` +
        `<div>Top Speed: <strong>${Math.round(g.stats.topSpeed)} km/h</strong></div><div>0-100: <strong>${g.stats.zeroTo100.toFixed(2)}s</strong></div>` +
        `<div>Weight: <strong>${Math.round(g.stats.weight)} kg</strong></div><div>PI Score: <strong>${g.stats.pi}</strong></div>`;
      const c = g.compare;
      const fmtD = (v, u) => `${v>=0?'+':''}${v.toFixed(1)} ${u}`;
      document.getElementById('compareDeltas').innerHTML =
        `HP: ${fmtD(c.hpDelta,'HP')} · Top: ${fmtD(c.topSpeedDelta,'km/h')}<br>0-100: ${fmtD(c.zeroTo100Delta,'s')} · Handling: ${fmtD(c.handlingDelta,'pts')}`;
      document.querySelectorAll('.car-card').forEach(card => card.classList.toggle('selected', card.dataset.id === g.selectedId));
    }
  }

  async function loadWorld() {
    worldData = await apiJson('/api/world');
    buildTrackMeshes(worldData);

    const list = document.getElementById('carList'), cmpSel = document.getElementById('compareSelect');
    list.innerHTML = ''; cmpSel.innerHTML = '';
    worldData.catalog.forEach(v => {
      const div = document.createElement('div');
      div.className = 'car-card'; div.dataset.id = v.id;
      div.innerHTML = `<div><strong>${v.name}</strong><div class="car-sub">${v.class} · ${Math.round(v.hp)} HP</div></div><div>${v.owned ? 'OWNED' : '$'+v.price.toLocaleString()}</div>`;
      div.onclick = () => postAction({ action: 'garageSelect', vehicleId: v.id });
      list.appendChild(div);
      const opt = document.createElement('option'); opt.value = v.id; opt.textContent = v.name; cmpSel.appendChild(opt);
    });

    const regList = document.getElementById('regionList');
    regList.innerHTML = '';
    (worldData.regions || []).forEach(r => {
      const modeMap = { circuit: 'circuit', downtown: 'sprint', docks: 'drift', alpine: 'timetrial', coastal: 'freeroam' };
      const item = document.createElement('div');
      item.className = 'region-item';
      item.innerHTML = `<strong>${r.name}</strong><small>${r.type} — ${r.desc}</small><div class="region-btns"></div>`;
      const btns = item.querySelector('.region-btns');
      const gpsBtn = document.createElement('button'); gpsBtn.className = 'mini-btn'; gpsBtn.textContent = 'Set GPS';
      gpsBtn.onclick = () => postAction({ action: 'setGps', pos: r.pos });
      const goBtn = document.createElement('button'); goBtn.className = 'mini-btn active'; goBtn.textContent = 'Fast Travel';
      goBtn.onclick = () => { postAction({ action: 'fastTravel', pos: r.pos, mode: modeMap[r.id] || 'freeroam' }); toggleModal('worldMapModal', false); };
      btns.appendChild(gpsBtn); btns.appendChild(goBtn);
      regList.appendChild(item);
    });
  }

  let latestState = null, stateFetchInFlight = false;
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
      if (s.vehicle && s.vehicle.wheels) {
        s.vehicle.wheels.forEach(w => {
          if (w.smoke > 5 && smokeParticles.length < 180) {
            smokeParticles.push({ pos: [s.vehicle.pos[0], s.vehicle.pos[1], 0.35], life: 1.0, vx: (Math.random()-0.5)*2.5, vy: (Math.random()-0.5)*2.5, vz: 1.2+Math.random()*1.4 });
          }
        });
      }
      syncUI(s);
      updateWebAudio(s.audio, s.screen === 'drive');
    } catch (_) {}
    stateFetchInFlight = false;
  }

  function renderWeatherOverlay(s) {
    if (weatherCanvas.width !== weatherCanvas.clientWidth || weatherCanvas.height !== weatherCanvas.clientHeight) {
      weatherCanvas.width = weatherCanvas.clientWidth;
      weatherCanvas.height = weatherCanvas.clientHeight;
    }
    wCtx.clearRect(0, 0, weatherCanvas.width, weatherCanvas.height);
    if (!s || s.screen !== 'drive') return;
    const wp = s.weatherProps || { rain: 0, snow: 0 };
    if (wp.rain > 0) {
      wCtx.strokeStyle = 'rgba(180, 220, 255, 0.38)'; wCtx.lineWidth = 1.2;
      for (let i = 0; i < Math.min(rainDrops.length, wp.rain); i++) {
        const d = rainDrops[i];
        d.y = (d.y + 0.032 * d.s) % 1;
        d.x = (d.x + 0.004) % 1;
        const x = d.x * weatherCanvas.width, y = d.y * weatherCanvas.height;
        wCtx.beginPath(); wCtx.moveTo(x, y); wCtx.lineTo(x + 3, y + d.l); wCtx.stroke();
      }
    } else if (wp.snow > 0) {
      wCtx.fillStyle = 'rgba(240, 248, 255, 0.65)';
      for (let i = 0; i < Math.min(rainDrops.length, wp.snow); i++) {
        const d = rainDrops[i];
        d.y = (d.y + 0.006 * d.s) % 1;
        d.x = (d.x + Math.sin(d.y * 12) * 0.001) % 1;
        wCtx.beginPath(); wCtx.arc(d.x * weatherCanvas.width, d.y * weatherCanvas.height, 2.2, 0, Math.PI * 2); wCtx.fill();
      }
    }
  }

  function renderFrame() {
    requestAnimationFrame(renderFrame);
    sendInputFrame();
    pollState();

    // Full HiDPI Retina resolution (eliminates pixelated rendering!)
    const dpr = Math.min(window.devicePixelRatio || 1, 2);
    const targetW = Math.floor(canvas.clientWidth * dpr);
    const targetH = Math.floor(canvas.clientHeight * dpr);
    if (canvas.width !== targetW || canvas.height !== targetH) {
      canvas.width = targetW;
      canvas.height = targetH;
    }
    gl.viewport(0, 0, canvas.width, canvas.height);
    gl.enable(gl.DEPTH_TEST);
    gl.enable(gl.BLEND);
    gl.blendFunc(gl.SRC_ALPHA, gl.ONE_MINUS_SRC_ALPHA);

    if (!latestState) return;
    const s = latestState;
    renderWeatherOverlay(s);

    // Dynamic Sky & Lighting by Time of Day & Weather
    const hr = s.timeOfDay || 15.5;
    const isNight = hr >= 19.5 || hr <= 5.5;
    const isSunset = (hr > 17.5 && hr < 19.5) || (hr > 5.5 && hr < 7.5);
    const skyCol = s.screen === 'garage' ? [0.06, 0.08, 0.13] : (isNight ? [0.03, 0.05, 0.11] : (isSunset ? [0.32, 0.18, 0.28] : [0.22, 0.48, 0.82]));
    const horCol = s.screen === 'garage' ? [0.08, 0.10, 0.16] : (isNight ? [0.05, 0.08, 0.15] : (isSunset ? [0.76, 0.42, 0.30] : [0.58, 0.74, 0.90]));
    const sunDir = isNight ? [-0.3, 0.6, -0.4] : (isSunset ? [0.8, 0.22, -0.5] : [0.55, 0.85, 0.35]);
    const wp = s.weatherProps || { fog: 0.0008, wetness: 0 };

    gl.clearColor(horCol[0], horCol[1], horCol[2], 1.0);
    gl.clear(gl.COLOR_BUFFER_BIT | gl.DEPTH_BUFFER_BIT);

    const aspect = canvas.width / Math.max(1, canvas.height);
    const camPosUE = s.screen === 'garage' ? s.garage.camPos : s.camera.pos;
    const camRotQ = s.screen === 'garage' ? s.garage.camRot : s.camera.rot;
    const camFov = s.screen === 'garage' ? s.garage.camFov : s.camera.fov;

    const camEyeGL = ueToGlPos(camPosUE);
    const camFwdUE = quatRotateVec(camRotQ, [1, 0, 0]);
    const camTargetGL = ueToGlPos([camPosUE[0] + camFwdUE[0]*10, camPosUE[1] + camFwdUE[1]*10, camPosUE[2] + camFwdUE[2]*10]);
    const viewProj = mat4Mul(mat4Perspective(camFov, aspect, 0.15, 2200.0), mat4LookAt(camEyeGL, camTargetGL, [0, 1, 0]));

    gl.uniformMatrix4fv(uViewProj, false, viewProj);
    gl.uniform3fv(uCamPos, camEyeGL);
    gl.uniform3fv(uSunDir, sunDir);
    gl.uniform3fv(uSkyColor, skyCol);
    gl.uniform3fv(uHorizonColor, horCol);
    gl.uniform1f(uFogDensity, s.screen === 'garage' ? 0.002 : wp.fog);
    gl.uniform1f(uAmbient, isNight ? 0.16 : 0.28);

    const idMat = new Float32Array([1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1]);

    if (s.screen === 'garage') {
      gl.uniformMatrix4fv(uModel, false, idMat);
      gl.uniform4fv(uColor, [0.11, 0.14, 0.20, 1.0]);
      gl.uniform1f(uMetallic, 0.7); gl.uniform1f(uRoughness, 0.20); gl.uniform1f(uEmissive, 0.0);
      gl.bindVertexArray(floorMesh.vao); gl.drawElements(gl.TRIANGLES, floorMesh.count, gl.UNSIGNED_SHORT, 0);

      const tRad = s.garage.turntableYaw * Math.PI / 180;
      const tQuat = [0, 0, Math.sin(tRad * 0.5), Math.cos(tRad * 0.5)];
      gl.uniformMatrix4fv(uModel, false, buildModelMatrixUE([0, 0, 0], tQuat));
      gl.uniform4fv(uColor, [0.20, 0.24, 0.32, 1.0]);
      gl.uniform1f(uMetallic, 0.88); gl.uniform1f(uRoughness, 0.16);
      gl.bindVertexArray(turntableMesh.vao); gl.drawElements(gl.TRIANGLES, turntableMesh.count, gl.UNSIGNED_SHORT, 0);

      drawVehicle(garageCarMesh, [0, 0, 0.08], tQuat, null, 0, s.appearance, { headLow: true, brake: false });
    } else {
      // Grass / Terrain
      gl.uniformMatrix4fv(uModel, false, idMat);
      gl.uniform4fv(uColor, wp.snow > 0 ? [0.78, 0.84, 0.90, 1] : (isNight ? [0.06, 0.10, 0.08, 1] : [0.16, 0.28, 0.17, 1]));
      gl.uniform1f(uMetallic, 0.05); gl.uniform1f(uRoughness, 0.92); gl.uniform1f(uEmissive, 0.0);
      gl.bindVertexArray(floorMesh.vao); gl.drawElements(gl.TRIANGLES, floorMesh.count, gl.UNSIGNED_SHORT, 0);

      if (worldExtraRoadsMesh) {
        gl.uniform4fv(uColor, [0.17, 0.18, 0.21, 1.0]);
        gl.uniform1f(uMetallic, wp.wetness * 0.5); gl.uniform1f(uRoughness, 0.7 - wp.wetness * 0.45);
        gl.bindVertexArray(worldExtraRoadsMesh.vao); gl.drawElements(gl.TRIANGLES, worldExtraRoadsMesh.count, gl.UNSIGNED_SHORT, 0);
      }

      if (trackAsphaltMesh) {
        gl.uniform4fv(uColor, wp.wetness > 0.3 ? [0.12, 0.14, 0.18, 1.0] : [0.18, 0.19, 0.22, 1.0]);
        gl.uniform1f(uMetallic, wp.wetness * 0.65); gl.uniform1f(uRoughness, 0.72 - wp.wetness * 0.52);
        gl.bindVertexArray(trackAsphaltMesh.vao); gl.drawElements(gl.TRIANGLES, trackAsphaltMesh.count, gl.UNSIGNED_SHORT, 0);

        gl.uniform4fv(uColor, [0.95, 0.96, 0.98, 0.85]); gl.uniform1f(uMetallic, 0.0); gl.uniform1f(uRoughness, 0.6);
        gl.bindVertexArray(trackDashesMesh.vao); gl.drawElements(gl.TRIANGLES, trackDashesMesh.count, gl.UNSIGNED_SHORT, 0);

        gl.uniform4fv(uColor, [0.85, 0.14, 0.14, 1.0]);
        gl.bindVertexArray(trackCurbRedMesh.vao); gl.drawElements(gl.TRIANGLES, trackCurbRedMesh.count, gl.UNSIGNED_SHORT, 0);

        gl.uniform4fv(uColor, [0.94, 0.95, 0.96, 1.0]);
        gl.bindVertexArray(trackCurbWhiteMesh.vao); gl.drawElements(gl.TRIANGLES, trackCurbWhiteMesh.count, gl.UNSIGNED_SHORT, 0);

        if (s.raceMode !== 'freeroam') {
          gl.uniform4fv(uColor, [0.35, 0.40, 0.48, 1.0]); gl.uniform1f(uMetallic, 0.5); gl.uniform1f(uRoughness, 0.4);
          gl.bindVertexArray(trackBarrierMesh.vao); gl.drawElements(gl.TRIANGLES, trackBarrierMesh.count, gl.UNSIGNED_SHORT, 0);
        }
      }

      // City Skyline Towers
      for (const t of sceneryTowers) {
        const tm = buildModelMatrixUE([t.x, t.y, t.h * 0.5], [0,0,0,1]);
        tm[0] *= t.w; tm[5] *= t.h; tm[10] *= t.w;
        gl.uniformMatrix4fv(uModel, false, tm);
        gl.uniform4fv(uColor, isNight ? [0.10, 0.15, 0.24, 1] : [0.24, 0.30, 0.38, 1]);
        gl.uniform1f(uMetallic, 0.4); gl.uniform1f(uRoughness, 0.4); gl.uniform1f(uEmissive, isNight ? 0.18 : 0.0);
        gl.bindVertexArray(unitBoxMesh.vao); gl.drawElements(gl.TRIANGLES, unitBoxMesh.count, gl.UNSIGNED_SHORT, 0);
      }

      // Checkpoints
      for (const cp of cpMeshes) {
        const isNext = Math.hypot(cp.pos[0] - s.hud.nextCP[0], cp.pos[1] - s.hud.nextCP[1]) < 2.0;
        const cpMat = buildModelMatrixUE([cp.pos[0], cp.pos[1], 1.8], [0,0,0,1]);
        cpMat[0] *= 2.0; cpMat[5] *= 3.4; cpMat[10] *= 2.0;
        gl.uniformMatrix4fv(uModel, false, cpMat);
        gl.uniform4fv(uColor, isNext ? [1.0, 0.85, 0.1, 0.65] : [0.1, 0.65, 0.95, 0.20]);
        gl.uniform1f(uEmissive, isNext ? 1.1 : 0.25);
        gl.bindVertexArray(unitBoxMesh.vao); gl.drawElements(gl.TRIANGLES, unitBoxMesh.count, gl.UNSIGNED_SHORT, 0);
      }

      // Drift smoke
      for (let i = smokeParticles.length - 1; i >= 0; i--) {
        const pt = smokeParticles[i];
        pt.life -= 0.035; pt.pos[0] += pt.vx*0.016; pt.pos[1] += pt.vy*0.016; pt.pos[2] += pt.vz*0.016;
        if (pt.life <= 0) { smokeParticles.splice(i, 1); continue; }
        const m = buildModelMatrixUE(pt.pos, [0,0,0,1]);
        const sz = (1.4 - pt.life) * 1.4;
        m[0] *= sz; m[5] *= sz; m[10] *= sz;
        gl.uniformMatrix4fv(uModel, false, m);
        gl.uniform4fv(uColor, [0.88, 0.90, 0.94, pt.life * 0.45]); gl.uniform1f(uEmissive, 0);
        gl.bindVertexArray(unitBoxMesh.vao); gl.drawElements(gl.TRIANGLES, unitBoxMesh.count, gl.UNSIGNED_SHORT, 0);
      }

      // Opponents
      const ops = s.opponents || (s.remote ? [s.remote] : []);
      ops.forEach(op => {
        const opApp = {
          paint: op.color || [0.95, 0.28, 0.15, 1], metallic: 0.78, roughness: 0.16,
          rimColor: [0.82, 0.84, 0.88, 1], neonOn: false, neonColor: [0,0,0,1], tint: 0.4, caliper: [0.9,0.2,0.2]
        };
        drawVehicle(remoteMeshes, op.pos, op.rot, op.wheels, 0, opApp, { headLow: isNight, brake: false });
      });

      // Player car
      drawVehicle(playerMeshes, s.vehicle.pos, s.vehicle.rot, s.vehicle.wheels, s.vehicle.steerWheelDeg, s.appearance, s.vehicle.lighting);

      if (s.effects.nitroInt > 0.05 && playerMeshes && playerMeshes.meta.exhaustTips) {
        for (const tip of playerMeshes.meta.exhaustTips) {
          const off = quatRotateVec(s.vehicle.rot, [tip[0] - s.effects.nitroLen * 0.5, tip[1], tip[2]]);
          const fm = buildModelMatrixUE([s.vehicle.pos[0]+off[0], s.vehicle.pos[1]+off[1], s.vehicle.pos[2]+off[2]], s.vehicle.rot);
          fm[0] *= 0.18; fm[5] *= 0.18; fm[10] *= s.effects.nitroLen;
          gl.uniformMatrix4fv(uModel, false, fm);
          gl.uniform4fv(uColor, [0.25, 0.80, 1.0, 0.90]); gl.uniform1f(uEmissive, 2.4);
          gl.bindVertexArray(unitBoxMesh.vao); gl.drawElements(gl.TRIANGLES, unitBoxMesh.count, gl.UNSIGNED_SHORT, 0);
        }
      }
    }
  }

  loadWorld().then(() => requestAnimationFrame(renderFrame));
})();
