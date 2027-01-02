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
  if (!gl) { alert('WebGL2 is required.'); return; }

  const weatherCanvas = document.getElementById('weatherCanvas');
  const wCtx = weatherCanvas.getContext('2d');

  // ---- Matrix & Quaternion Math ----
  function mat4Perspective(fovDeg, aspect, near, far) {
    const f = 1.0 / Math.tan((fovDeg * Math.PI / 180) * 0.5);
    const nf = 1.0 / (near - far);
    return new Float32Array([f/aspect,0,0,0, 0,f,0,0, 0,0,(far+near)*nf,-1, 0,0,(2*far*near)*nf,0]);
  }
  function mat4Mul(a, b) {
    const o = new Float32Array(16);
    for (let c = 0; c < 4; c++) {
      for (let r = 0; r < 4; r++) {
        o[c*4+r] = a[r]*b[c*4] + a[4+r]*b[c*4+1] + a[8+r]*b[c*4+2] + a[12+r]*b[c*4+3];
      }
    }
    return o;
  }
  function mat4Ortho(l, r, b, t, n, f) {
    const lr = 1 / (l - r), bt = 1 / (b - t), nf = 1 / (n - f);
    return new Float32Array([
      -2*lr, 0, 0, 0,  0, -2*bt, 0, 0,  0, 0, 2*nf, 0,
      (l+r)*lr, (t+b)*bt, (f+n)*nf, 1
    ]);
  }
  function ueToGlPos(p) { return [p[1], p[2], -p[0]]; }
  function quatRotateVec(q, v) {
    const tx = 2*(q[1]*v[2] - q[2]*v[1]), ty = 2*(q[2]*v[0] - q[0]*v[2]), tz = 2*(q[0]*v[1] - q[1]*v[0]);
    return [v[0]+q[3]*tx+(q[1]*tz-q[2]*ty), v[1]+q[3]*ty+(q[2]*tx-q[0]*tz), v[2]+q[3]*tz+(q[0]*ty-q[1]*tx)];
  }
  function quatMul(a, b) {
    return [
      a[3]*b[0]+a[0]*b[3]+a[1]*b[2]-a[2]*b[1], a[3]*b[1]-a[0]*b[2]+a[1]*b[3]+a[2]*b[0],
      a[3]*b[2]+a[0]*b[1]-a[1]*b[0]+a[2]*b[3], a[3]*b[3]-a[0]*b[0]-a[1]*b[1]-a[2]*b[2]
    ];
  }
  function mat4LookAt(eye, target, up) {
    let zx = eye[0]-target[0], zy = eye[1]-target[1], zz = eye[2]-target[2];
    const zLen = Math.hypot(zx, zy, zz) || 1; zx /= zLen; zy /= zLen; zz /= zLen;
    let xx = up[1]*zz - up[2]*zy, xy = up[2]*zx - up[0]*zz, xz = up[0]*zy - up[1]*zx;
    const xLen = Math.hypot(xx, xy, xz) || 1; xx /= xLen; xy /= xLen; xz /= xLen;
    const yx = zy*xz - zz*xy, yy = zz*xx - zx*xz, yz = zx*xy - zy*xx;
    return new Float32Array([
      xx,yx,zx,0, xy,yy,zy,0, xz,yz,zz,0,
      -(xx*eye[0]+xy*eye[1]+xz*eye[2]), -(yx*eye[0]+yy*eye[1]+yz*eye[2]), -(zx*eye[0]+zy*eye[1]+zz*eye[2]), 1
    ]);
  }
  function buildModelMatrixUE(posUE, rotQuatUE) {
    const fwd = quatRotateVec(rotQuatUE, [1,0,0]), right = quatRotateVec(rotQuatUE, [0,1,0]), up = quatRotateVec(rotQuatUE, [0,0,1]);
    const gX = ueToGlPos(right), gY = ueToGlPos(up), gZ = ueToGlPos([-fwd[0],-fwd[1],-fwd[2]]), gP = ueToGlPos(posUE);
    return new Float32Array([gX[0],gX[1],gX[2],0, gY[0],gY[1],gY[2],0, gZ[0],gZ[1],gZ[2],0, gP[0],gP[1],gP[2],1]);
  }

  // ---- Real-Time 2048x2048 Shadow Depth Pass + PEAK GRAPHICS Dual-Layer Clearcoat & Atmospheric Shader ----
  const shadowVsSrc = `#version 300 es
  layout(location=0) in vec3 aPosUE;
  uniform mat4 uLightVP;
  uniform mat4 uModel;
  void main() {
    vec3 posGL = vec3(aPosUE.y, aPosUE.z, -aPosUE.x);
    gl_Position = uLightVP * uModel * vec4(posGL, 1.0);
  }`;
  const shadowFsSrc = `#version 300 es
  precision mediump float;
  void main() {}`;

  const vsSrc = `#version 300 es
  layout(location=0) in vec3 aPosUE;
  layout(location=1) in vec3 aNormUE;
  uniform mat4 uViewProj;
  uniform mat4 uLightViewProj;
  uniform mat4 uModel;
  out vec3 vNormal;
  out vec3 vWorldPos;
  out vec3 vLocalPos;
  out vec4 vLightSpacePos;
  void main() {
    vLocalPos = aPosUE;
    vec3 posGL = vec3(aPosUE.y, aPosUE.z, -aPosUE.x);
    vec3 normGL = vec3(aNormUE.y, aNormUE.z, -aNormUE.x);
    vec4 wp = uModel * vec4(posGL, 1.0);
    vWorldPos = wp.xyz;
    vNormal = normalize(mat3(uModel) * normGL);
    vLightSpacePos = uLightViewProj * wp;
    gl_Position = uViewProj * wp;
  }`;

  const fsSrc = `#version 300 es
  precision highp float;
  in vec3 vNormal;
  in vec3 vWorldPos;
  in vec3 vLocalPos;
  in vec4 vLightSpacePos;
  uniform sampler2D uShadowMap;
  uniform vec4 uColor;
  uniform vec3 uCamPos;
  uniform vec3 uSunDir;
  uniform vec3 uSkyColor;
  uniform vec3 uHorizonColor;
  uniform vec3 uCarPos;
  uniform vec3 uCarFwd;
  uniform float uHeadlightOn;
  uniform float uBrakeOn;
  uniform float uTimeSec;
  uniform float uMetallic;
  uniform float uRoughness;
  uniform float uEmissive;
  uniform float uFogDensity;
  uniform float uAmbient;
  uniform float uNightFactor;
  uniform float uCloudCover;
  uniform float uAoStrength;
  uniform int uMatMode; // 0=PBR, 1=Skyscraper, 2=Asphalt, 3=SoftParticle, 4=SkyDome
  out vec4 outColor;

  float hash21(vec2 p) {
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
  }
  float noise2(vec2 p) {
    vec2 i = floor(p), f = fract(p);
    f = f*f*(3.0 - 2.0*f);
    return mix(mix(hash21(i), hash21(i + vec2(1.0, 0.0)), f.x),
               mix(hash21(i + vec2(0.0, 1.0)), hash21(i + vec2(1.0, 1.0)), f.x), f.y);
  }
  float fbm(vec2 p) {
    float v = 0.0, a = 0.5;
    for (int i = 0; i < 4; i++) { v += a * noise2(p); p *= 2.03; a *= 0.5; }
    return v;
  }

  vec3 sampleEnvReflection(vec3 R, vec3 L1) {
    float up = clamp(R.y * 0.5 + 0.5, 0.0, 1.0);
    vec3 env = mix(uHorizonColor * 0.85, uSkyColor * 1.25, pow(up, 0.55));
    // Crisp horizon glow ribbon + Forza/GT7 studio overhead softbox strip on clearcoat & glass
    float horizonBand = exp(-abs(R.y) * 14.0) * (1.0 - uNightFactor * 0.55);
    env += mix(uHorizonColor, vec3(1.0, 0.96, 0.90), 0.45) * horizonBand * 0.65;
    float studioStrip = smoothstep(0.62, 0.88, R.y) * smoothstep(0.35, 0.95, abs(R.x));
    env += vec3(0.92, 0.96, 1.05) * studioStrip * 0.38;
    float sd = max(dot(R, L1), 0.0);
    env += vec3(1.5, 1.32, 1.05) * pow(sd, 56.0) * (1.0 - uNightFactor * 0.65);
    if (R.y < 0.0) env *= 0.48;
    return env;
  }

  float sampleShadowPCF(vec3 N, vec3 L) {
    vec3 proj = vLightSpacePos.xyz / max(0.0001, vLightSpacePos.w) * 0.5 + 0.5;
    if (proj.x < 0.02 || proj.x > 0.98 || proj.y < 0.02 || proj.y > 0.98 || proj.z > 0.995) return 1.0;
    float bias = max(0.0018 * (1.0 - abs(dot(N, L))), 0.00055);
    float texel = 1.0 / 2048.0;
    float vis = 0.0;
    for (int x = -1; x <= 1; x++) {
      for (int y = -1; y <= 1; y++) {
        float d = texture(uShadowMap, proj.xy + vec2(float(x), float(y)) * texel).r;
        vis += (proj.z - bias > d) ? 0.0 : 1.0;
      }
    }
    return vis / 9.0;
  }

  void main() {
    if (uMatMode == 4) {
      vec3 dir = normalize(vWorldPos - uCamPos);
      float h = clamp(dir.y, 0.0, 1.0);
      vec3 sky = mix(uHorizonColor, uSkyColor, pow(h, 0.50));
      float sunDot = max(dot(dir, normalize(uSunDir)), 0.0);
      vec3 sunCol = mix(vec3(1.0, 0.52, 0.22), vec3(1.0, 0.96, 0.88), clamp(uSunDir.y * 2.2, 0.0, 1.0));
      sky += sunCol * pow(sunDot, 12.0) * (1.0 - uNightFactor * 0.72) * 0.58;
      sky += vec3(1.35, 1.28, 1.12) * smoothstep(0.9972, 0.9993, sunDot) * (1.0 - uNightFactor * 0.45);
      // Volumetric drifting FBM clouds
      if (dir.y > 0.03) {
        vec2 cuv = dir.xz / (dir.y + 0.14) * 1.4 + vec2(uTimeSec * 0.012, uTimeSec * 0.005);
        float cLow = mix(0.62, 0.24, clamp(uCloudCover, 0.0, 1.0));
        float c = smoothstep(cLow, cLow + 0.32, fbm(cuv));
        vec3 cloudLit = mix(vec3(0.94, 0.96, 1.0), sunCol * 1.1, clamp(1.0 - uSunDir.y * 1.5, 0.0, 0.85));
        cloudLit = mix(cloudLit, vec3(0.14, 0.18, 0.28), uNightFactor * 0.82);
        sky = mix(sky, cloudLit, c * smoothstep(0.03, 0.22, dir.y) * (0.45 + uCloudCover * 0.48));
      }
      if (uNightFactor > 0.25 && dir.y > 0.06) {
        float sc = hash21(floor(dir.xz / max(0.08, dir.y) * 130.0));
        if (sc > 0.9935) sky += vec3(0.95, 0.98, 1.0) * uNightFactor * 0.95;
      }
      outColor = vec4(sky, 1.0);
      return;
    }

    if (uMatMode == 3) {
      float r2 = dot(vLocalPos.yz, vLocalPos.yz) * 4.2 + vLocalPos.x * vLocalPos.x * 4.2;
      float alpha = exp(-r2 * 2.8) * uColor.a;
      if (alpha < 0.01) discard;
      outColor = vec4(uColor.rgb, alpha);
      return;
    }

    vec3 N = normalize(vNormal);
    vec3 V = normalize(uCamPos - vWorldPos);
    vec3 L1 = normalize(uSunDir);
    vec3 L2 = normalize(vec3(-uSunDir.x, 0.55, -uSunDir.z));
    vec3 baseCol = uColor.rgb;
    float met = uMetallic;
    float rough = uRoughness;
    float em = uEmissive;

    if (uMatMode == 1) {
      float isWall = step(abs(N.y), 0.5);
      if (isWall > 0.5) {
        float coordU = abs(N.x) > 0.5 ? vWorldPos.z : vWorldPos.x;
        float floorY = vWorldPos.y;
        if (floorY < 5.6) {
          // Ground-floor Shops, Cafes, Showrooms & Retail Arcades
          float sx = fract(coordU * 0.22);
          float isShopGlass = step(0.12, sx) * step(sx, 0.88) * step(0.45, floorY) * step(floorY, 4.4);
          if (isShopGlass > 0.5) {
            met = 0.85; rough = 0.08;
            float shRnd = hash21(vec2(floor(coordU * 0.22), floor(vWorldPos.x * 0.1 + vWorldPos.z * 0.1)));
            vec3 shopInterior = shRnd > 0.65 ? vec3(0.75, 0.94, 1.05) : (shRnd > 0.30 ? vec3(1.12, 0.86, 0.52) : vec3(1.04, 0.68, 0.78));
            baseCol = mix(vec3(0.18, 0.26, 0.32), shopInterior, 0.55 + uNightFactor * 0.45);
            em = 0.55 + uNightFactor * 0.95;
          } else {
            met = 0.18; rough = 0.62;
            baseCol = baseCol * 0.55;
          }
        } else {
          float gx = fract(coordU * 0.32);
          float gy = fract(floorY * 0.28);
          float isWin = step(0.13, gx) * step(gx, 0.87) * step(0.18, gy) * step(gy, 0.84);
          vec2 cellId = vec2(floor(coordU * 0.32), floor(floorY * 0.28));
          float rnd = hash21(cellId);
          if (isWin > 0.5) {
            met = 0.92; rough = 0.06;
            vec3 glassBase = mix(baseCol * 0.38, vec3(0.10, 0.22, 0.35), 0.78);
            float litChance = step(0.38, rnd) * clamp(uNightFactor + 0.16, 0.0, 1.0);
            vec3 winGlow = rnd > 0.72 ? vec3(0.72, 0.92, 1.08) : vec3(1.10, 0.86, 0.52);
            baseCol = mix(glassBase, winGlow, litChance * 0.90);
            em = litChance * 1.25;
          } else {
            met = 0.28; rough = 0.64;
            baseCol *= 0.82;
          }
        }
      }
    } else if (uMatMode == 2) {
      // Asphalt micro-bump normal mapping + wet puddles + tire wear tracks
      float n1 = noise2(vWorldPos.xz * 4.5);
      float n2 = noise2(vWorldPos.xz * 14.0);
      N = normalize(N + vec3((n1 - 0.5) * 0.10, 0.0, (n2 - 0.5) * 0.10));
      float puddle = smoothstep(0.52, 0.82, fbm(vWorldPos.xz * 0.08));
      baseCol += vec3((n2 - 0.5) * 0.032);
      rough = clamp(rough - puddle * (1.0 - rough) * 0.48, 0.04, 0.92);
      met = clamp(met + puddle * 0.22, 0.0, 0.85);
    } else if (uMatMode == 5) {
      // GTA V Coastal Ocean Water with animated capillary waves
      float w1 = noise2(vWorldPos.xz * 0.16 + vec2(uTimeSec * 0.45, uTimeSec * 0.25));
      float w2 = noise2(vWorldPos.xz * 0.42 - vec2(uTimeSec * 0.30, uTimeSec * 0.55));
      N = normalize(vec3((w1 - 0.5) * 0.22, 1.0, (w2 - 0.5) * 0.22));
      baseCol = mix(vec3(0.03, 0.16, 0.28), vec3(0.07, 0.30, 0.42), w1);
      met = 0.72; rough = 0.07;
    }

    float shadow = sampleShadowPCF(N, L1);
    float sunVis = mix(0.28 + uNightFactor * 0.52, 1.0, shadow);
    // Screen/contact Ambient Occlusion darkening ground-wall seams & undercarriage cavity
    float groundCrevice = (1.0 - abs(N.y)) * smoothstep(4.2, 0.0, vWorldPos.y) * 0.36;
    float carCavity = (uMatMode == 2) ? smoothstep(3.2, 0.4, length(vWorldPos.xz - uCarPos.xz)) * 0.44 : 0.0;
    float ao = clamp(1.0 - uAoStrength * (groundCrevice + carCavity), 0.35, 1.0);
    float diff = (max(dot(N, L1), 0.0) * 1.02 * sunVis + max(dot(N, L2), 0.0) * 0.30 + uAmbient) * ao;
    vec3 H = normalize(L1 + V);
    float shininess = mix(260.0, 14.0, rough);
    float spec = pow(max(dot(N, H), 0.0), shininess) * mix(0.26, 1.85, met) * sunVis;
    float clearCoat = pow(max(dot(N, H), 0.0), 460.0) * (0.45 + 0.95 * met) * sunVis;
    float fresnel = pow(1.0 - max(dot(N, V), 0.0), 3.2) * (0.28 + 0.68 * met);
    vec3 envReflect = sampleEnvReflection(reflect(-V, N), L1);
    vec3 col = baseCol * diff + vec3(1.0, 0.97, 0.92) * (spec + clearCoat) + envReflect * fresnel * (1.0 - rough * 0.58);
    col += baseCol * em;

    // Analytical Car Headlight Cones + Brake Tail Glow + Streetlamp Pools on Road
    if (uHeadlightOn > 0.1 && (uMatMode == 2 || uMatMode == 0)) {
      vec3 toFrag = vWorldPos - uCarPos;
      float d = length(toFrag);
      if (d > 1.2 && d < 58.0) {
        vec3 dirF = toFrag / d;
        float cone = smoothstep(0.76, 0.97, dot(dirF, normalize(uCarFwd)));
        float atten = (1.0 - d / 58.0);
        col += vec3(1.05, 0.98, 0.86) * baseCol * cone * atten * atten * 2.2 * uHeadlightOn;
      }
    }
    if (uBrakeOn > 0.1 && uMatMode == 2) {
      float dRear = length(vWorldPos - (uCarPos - uCarFwd * 2.4));
      if (dRear < 8.0) {
        col += vec3(0.95, 0.08, 0.06) * (1.0 - dRear / 8.0) * 0.45 * uBrakeOn;
      }
    }
    if (uNightFactor > 0.2 && uMatMode == 2) {
      // Warm pools from avenue streetlamps spaced every 56m
      float gx = mod(abs(vWorldPos.z), 56.0) - 28.0;
      float lamp = exp(-(gx * gx) * 0.012);
      col += vec3(0.45, 0.34, 0.18) * lamp * uNightFactor * 0.35;
    }

    float dist = length(uCamPos - vWorldPos);
    float fog = 1.0 - exp(-dist * uFogDensity);
    col = mix(col, uHorizonColor, clamp(fog, 0.0, 0.92));
    outColor = vec4(col, uColor.a);
  }`;

  // ---- Post-Processing Shader: ACES Filmic Tone Mapping + 9-Tap Bloom + Vignette ----
  const postVsSrc = `#version 300 es
  layout(location=0) in vec2 aQuad;
  out vec2 vUV;
  void main() { vUV = aQuad * 0.5 + 0.5; gl_Position = vec4(aQuad, 0.0, 1.0); }`;

  const postFsSrc = `#version 300 es
  precision highp float;
  in vec2 vUV;
  uniform sampler2D uSceneTex;
  uniform vec2 uTexelSize;
  uniform float uBloomStrength;
  uniform float uSpeedRatio;
  uniform float uMotionBlur;
  out vec4 outColor;

  vec3 aces(vec3 x) {
    return clamp((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0);
  }

  void main() {
    vec2 dirC = vUV - vec2(0.5);
    float ca = uSpeedRatio * 0.0022;
    vec3 col = vec3(
      texture(uSceneTex, vUV + dirC * ca).r,
      texture(uSceneTex, vUV).g,
      texture(uSceneTex, vUV - dirC * ca).b
    );
    // High-Speed Radial Motion Blur on Peripheral Screen Space
    float mbAmt = smoothstep(0.32, 1.0, uSpeedRatio) * uMotionBlur * clamp(length(dirC) * 1.6, 0.0, 1.0);
    if (mbAmt > 0.002) {
      vec3 mbAcc = col;
      for (int m = 1; m <= 5; m++) {
        mbAcc += texture(uSceneTex, vUV - dirC * (mbAmt * 0.014 * float(m))).rgb;
      }
      col = mbAcc / 6.0;
    }
    vec3 bloom = vec3(0.0);
    float wSum = 0.0;
    if (uBloomStrength > 0.01) {
      for (int x = -3; x <= 3; x++) {
        for (int y = -3; y <= 3; y++) {
          vec3 s = texture(uSceneTex, vUV + vec2(float(x), float(y)) * uTexelSize * 2.4).rgb;
          float lum = dot(s, vec3(0.2126, 0.7152, 0.0722));
          float w = smoothstep(0.78, 1.45, lum);
          bloom += s * w;
          wSum += 1.0;
        }
      }
      col += (bloom / max(1.0, wSum)) * uBloomStrength;
    }
    col = aces(col * 1.12);
    vec2 vig = vUV * (1.0 - vUV);
    float vFactor = pow(clamp(vig.x * vig.y * 16.0, 0.0, 1.0), 0.14 + uSpeedRatio * 0.14);
    col *= mix(0.80, 1.0, vFactor);
    outColor = vec4(col, 1.0);
  }`;

  function compileShader(type, src) { const s = gl.createShader(type); gl.shaderSource(s, src); gl.compileShader(s); return s; }
  function linkProg(vs, fs) {
    const p = gl.createProgram();
    gl.attachShader(p, compileShader(gl.VERTEX_SHADER, vs));
    gl.attachShader(p, compileShader(gl.FRAGMENT_SHADER, fs));
    gl.linkProgram(p);
    return p;
  }

  const prog = linkProg(vsSrc, fsSrc);
  const shadowProg = linkProg(shadowVsSrc, shadowFsSrc);
  const postProg = linkProg(postVsSrc, postFsSrc);

  const sLightVPLoc = gl.getUniformLocation(shadowProg, 'uLightVP');
  const sModelLoc = gl.getUniformLocation(shadowProg, 'uModel');

  gl.useProgram(prog);
  const uViewProj = gl.getUniformLocation(prog, 'uViewProj');
  const uLightViewProj = gl.getUniformLocation(prog, 'uLightViewProj');
  const uShadowMap = gl.getUniformLocation(prog, 'uShadowMap');
  const uModel = gl.getUniformLocation(prog, 'uModel');
  const uColor = gl.getUniformLocation(prog, 'uColor');
  const uCamPos = gl.getUniformLocation(prog, 'uCamPos');
  const uSunDir = gl.getUniformLocation(prog, 'uSunDir');
  const uSkyColor = gl.getUniformLocation(prog, 'uSkyColor');
  const uHorizonColor = gl.getUniformLocation(prog, 'uHorizonColor');
  const uCarPos = gl.getUniformLocation(prog, 'uCarPos');
  const uCarFwd = gl.getUniformLocation(prog, 'uCarFwd');
  const uHeadlightOn = gl.getUniformLocation(prog, 'uHeadlightOn');
  const uBrakeOn = gl.getUniformLocation(prog, 'uBrakeOn');
  const uTimeSec = gl.getUniformLocation(prog, 'uTimeSec');
  const uMetallic = gl.getUniformLocation(prog, 'uMetallic');
  const uRoughness = gl.getUniformLocation(prog, 'uRoughness');
  const uEmissive = gl.getUniformLocation(prog, 'uEmissive');
  const uFogDensity = gl.getUniformLocation(prog, 'uFogDensity');
  const uAmbient = gl.getUniformLocation(prog, 'uAmbient');
  const uNightFactor = gl.getUniformLocation(prog, 'uNightFactor');
  const uCloudCover = gl.getUniformLocation(prog, 'uCloudCover');
  const uAoStrength = gl.getUniformLocation(prog, 'uAoStrength');
  const uMatMode = gl.getUniformLocation(prog, 'uMatMode');

  const pTexLoc = gl.getUniformLocation(postProg, 'uSceneTex');
  const pTexelLoc = gl.getUniformLocation(postProg, 'uTexelSize');
  const pBloomLoc = gl.getUniformLocation(postProg, 'uBloomStrength');
  const pSpeedLoc = gl.getUniformLocation(postProg, 'uSpeedRatio');
  const pMotionBlurLoc = gl.getUniformLocation(postProg, 'uMotionBlur');

  const QUALITY_PRESETS = {
    Low:    { dprCap: 0.80, shadows: false, lodDist: 750,  bloom: 0.0, motionBlur: 0.0, ao: 0.25 },
    Medium: { dprCap: 1.05, shadows: true,  lodDist: 1450, bloom: 0.55, motionBlur: 0.45, ao: 0.60 },
    High:   { dprCap: 1.50, shadows: true,  lodDist: 2500, bloom: 1.00, motionBlur: 0.85, ao: 0.90 },
    Ultra:  { dprCap: 2.00, shadows: true,  lodDist: 3800, bloom: 1.25, motionBlur: 1.15, ao: 1.05 }
  };
  let gfxSettings = { quality: 'High', engineVol: 0.75, musicVol: 0.40, envVol: 0.70 };
  try { Object.assign(gfxSettings, JSON.parse(localStorage.getItem('apex_settings_v1') || '{}')); } catch (_) {}
  function isInFrustumLOD(px, py, radius, camPosUE, camFwdUE, maxDist) {
    const dx = px - camPosUE[0], dy = py - camPosUE[1];
    const dist = Math.hypot(dx, dy);
    if (dist > maxDist) return false;
    if (dist < radius + 35) return true;
    const dot = dx * camFwdUE[0] + dy * camFwdUE[1];
    return dot > -radius - 25;
  }

  // Fullscreen quad VAO for post-processing
  const quadVao = gl.createVertexArray();
  gl.bindVertexArray(quadVao);
  const quadVbo = gl.createBuffer();
  gl.bindBuffer(gl.ARRAY_BUFFER, quadVbo);
  gl.bufferData(gl.ARRAY_BUFFER, new Float32Array([-1,-1, 1,-1, -1,1, 1,1]), gl.STATIC_DRAW);
  gl.enableVertexAttribArray(0); gl.vertexAttribPointer(0, 2, gl.FLOAT, false, 0, 0);

  // 2048x2048 Sun Shadow Depth Map FBO
  const SHADOW_RES = 2048;
  const shadowFBO = gl.createFramebuffer();
  const shadowTex = gl.createTexture();
  gl.bindTexture(gl.TEXTURE_2D, shadowTex);
  gl.texImage2D(gl.TEXTURE_2D, 0, gl.DEPTH_COMPONENT24, SHADOW_RES, SHADOW_RES, 0, gl.DEPTH_COMPONENT, gl.UNSIGNED_INT, null);
  gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.NEAREST);
  gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, gl.NEAREST);
  gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE);
  gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE);
  gl.bindFramebuffer(gl.FRAMEBUFFER, shadowFBO);
  gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.DEPTH_ATTACHMENT, gl.TEXTURE_2D, shadowTex, 0);
  gl.bindFramebuffer(gl.FRAMEBUFFER, null);

  // Offscreen FBO (RGBA16F if available for true HDR bloom, else RGBA8)
  const hasHalfFloat = !!gl.getExtension('EXT_color_buffer_float');
  let fbo = null, fboTex = null, fboDepth = null, fboW = 0, fboH = 0;
  function ensureFBO(w, h) {
    if (fbo && fboW === w && fboH === h) return;
    fboW = w; fboH = h;
    if (fbo) { gl.deleteFramebuffer(fbo); gl.deleteTexture(fboTex); gl.deleteRenderbuffer(fboDepth); }
    fbo = gl.createFramebuffer();
    gl.bindFramebuffer(gl.FRAMEBUFFER, fbo);
    fboTex = gl.createTexture();
    gl.bindTexture(gl.TEXTURE_2D, fboTex);
    gl.texImage2D(gl.TEXTURE_2D, 0, hasHalfFloat ? gl.RGBA16F : gl.RGBA8, w, h, 0, gl.RGBA, hasHalfFloat ? gl.HALF_FLOAT : gl.UNSIGNED_BYTE, null);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.LINEAR);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, gl.LINEAR);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE);
    gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.COLOR_ATTACHMENT0, gl.TEXTURE_2D, fboTex, 0);

    fboDepth = gl.createRenderbuffer();
    gl.bindRenderbuffer(gl.RENDERBUFFER, fboDepth);
    gl.renderbufferStorage(gl.RENDERBUFFER, gl.DEPTH_COMPONENT24, w, h);
    gl.framebufferRenderbuffer(gl.FRAMEBUFFER, gl.DEPTH_ATTACHMENT, gl.RENDERBUFFER, fboDepth);
    gl.bindFramebuffer(gl.FRAMEBUFFER, null);
  }

  function uploadMesh(m) {
    const vao = gl.createVertexArray();
    gl.bindVertexArray(vao);
    const vbo = gl.createBuffer(); gl.bindBuffer(gl.ARRAY_BUFFER, vbo);
    gl.bufferData(gl.ARRAY_BUFFER, new Float32Array(m.verts), gl.STATIC_DRAW);
    gl.enableVertexAttribArray(0); gl.vertexAttribPointer(0, 3, gl.FLOAT, false, 0, 0);
    const nbo = gl.createBuffer(); gl.bindBuffer(gl.ARRAY_BUFFER, nbo);
    gl.bufferData(gl.ARRAY_BUFFER, new Float32Array(m.norms), gl.STATIC_DRAW);
    gl.enableVertexAttribArray(1); gl.vertexAttribPointer(1, 3, gl.FLOAT, false, 0, 0);
    const ibo = gl.createBuffer(); gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, ibo);
    const idxArray = m.verts.length / 3 > 65535 ? new Uint32Array(m.tris) : new Uint16Array(m.tris);
    gl.bufferData(gl.ELEMENT_ARRAY_BUFFER, idxArray, gl.STATIC_DRAW);
    return { vao, count: m.tris.length, section: m.section, idxType: idxArray instanceof Uint32Array ? gl.UNSIGNED_INT : gl.UNSIGNED_SHORT };
  }

  function buildBoxArrays(verts, norms, tris, cx, cy, cz, hx, hy, hz) {
    const x0=cx-hx, x1=cx+hx, y0=cy-hy, y1=cy+hy, z0=cz-hz, z1=cz+hz;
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
  function buildConeArrays(verts, norms, tris, cx, cy, cz, r, h, segs) {
    const base = verts.length / 3;
    verts.push(cx, cy, cz + h); norms.push(0, 0, 1);
    for (let i = 0; i <= segs; i++) {
      const a = (i / segs) * Math.PI * 2, c = Math.cos(a), s = Math.sin(a);
      verts.push(cx + c * r, cy + s * r, cz);
      norms.push(c * 0.78, s * 0.78, 0.62);
    }
    for (let i = 0; i < segs; i++) tris.push(base, base + 1 + i, base + 2 + i);
  }
  function makeBoxMesh(cx, cy, cz, hx, hy, hz) {
    const v=[], n=[], t=[]; buildBoxArrays(v, n, t, cx, cy, cz, hx, hy, hz);
    return uploadMesh({ verts:v, norms:n, tris:t, section:0 });
  }
  function makeSkySphere() {
    const v=[], n=[], t=[], rings=16, segs=32, r=1500;
    for (let i=0; i<=rings; i++) {
      const phi = (i/rings)*Math.PI;
      for (let j=0; j<=segs; j++) {
        const th = (j/segs)*Math.PI*2;
        const x=Math.sin(phi)*Math.cos(th)*r, y=Math.sin(phi)*Math.sin(th)*r, z=Math.cos(phi)*r;
        v.push(x, y, z); n.push(-x/r, -y/r, -z/r);
      }
    }
    for (let i=0; i<rings; i++) for (let j=0; j<segs; j++) { const a=i*(segs+1)+j, b=a+segs+1; t.push(a,b,a+1, b,b+1,a+1); }
    return uploadMesh({ verts:v, norms:n, tris:t, section:0 });
  }

  const skyDomeMesh = makeSkySphere();
  const unitBoxMesh = makeBoxMesh(0, 0, 0, 0.5, 0.5, 0.5);
  const floorMesh = makeBoxMesh(0, 0, -0.05, 3600, 3600, 0.05);
  const shadowMesh = makeBoxMesh(0, 0, 0.025, 2.25, 0.96, 0.005);
  const turntableMesh = makeBoxMesh(0, 0, -0.04, 3.0, 3.0, 0.04);

  // ---- City Environment, Highways, Petrol Bunks & Traffic Signals ----
  let worldData = null;
  let brazilMapData = null;
  let mapViewMode = 'brazil'; // 'brazil' (27 States & 5,570 Cities) or 'streets' (Inter-City Highways)
  let cityRoadMesh=null, cityDashesMesh=null, cityYellowMesh=null, cityCrosswalkMesh=null;
  let citySidewalkMesh=null, cityParkMesh=null, cityTreeTrunkMesh=null, cityTreeLeafMesh=null;
  let cityLampPoleMesh=null, cityLampBulbMesh=null, signalGreenMesh=null, signalRedMesh=null;
  let cityBeachMesh=null, cityOceanMesh=null, cityNeonSignMesh=null;
  let cityMountainMesh=null, cityPierMesh=null, cityYachtMesh=null, cityPalmLeafMesh=null, cityBridgeMesh=null;
  let cityAwningRedMesh=null, cityAwningTealMesh=null, cityAwningAmberMesh=null, cityPropsMesh=null, cityShopSignMesh=null;
  let cityLandmarkWhiteMesh=null;
  let bunkCanopyMesh=null, bunkSignMesh=null, bunkPadMesh=null, bunkPumpMesh=null;
  let tunnelShellMesh=null, tunnelLightMesh=null, rampMesh=null, rampSignMesh=null, dealerMesh=null, garageBeaconMesh=null;
  let buildingGroups = [], cpMeshes = [];
  let playerMeshes=null, remoteMeshes=null, garageCarMesh=null, loadedMeshVersion=-1;
  const customGlbChassisByVehicle = {};
  const smokeParticles=[], dustParticles=[], airStreaks=[], rainDrops=[], skidMarks=[];
  for (let i=0; i<260; i++) rainDrops.push({ x:Math.random(), y:Math.random(), l:14+Math.random()*20, s:0.7+Math.random()*0.7 });

  function buildCityMeshes(world) {
    const streets = world.cityStreets || [];
    const rV=[],rN=[],rT=[], dV=[],dN=[],dT=[], yV=[],yN=[],yT=[], cV=[],cN=[],cT=[];
    const sV=[],sN=[],sT=[], pV=[],pN=[],pT=[], trV=[],trN=[],trT=[], lfV=[],lfN=[],lfT=[];
    const lpV=[],lpN=[],lpT=[], lbV=[],lbN=[],lbT=[], sgV=[],sgN=[],sgT=[], srV=[],srN=[],srT=[];
    const bhV=[],bhN=[],bhT=[], ocV=[],ocN=[],ocT=[], nsV=[],nsN=[],nsT=[];
    const mtV=[],mtN=[],mtT=[], prV=[],prN=[],prT=[], ytV=[],ytN=[],ytT=[], plV=[],plN=[],plT=[], brV=[],brN=[],brT=[];
    const awRV=[],awRN=[],awRT=[], awTV=[],awTN=[],awTT=[], awAV=[],awAN=[],awAT=[], prpV=[],prpN=[],prpT=[], ssnV=[],ssnN=[],ssnT=[];
    const lmV=[],lmN=[],lmT=[], bcV=[],bcN=[],bcT=[], bsV=[],bsN=[],bsT=[], bpV=[],bpN=[],bpT=[], bpuV=[],bpuN=[],bpuT=[];
    const tsV=[],tsN=[],tsT=[], tlV=[],tlN=[],tlT=[], rmV=[],rmN=[],rmT=[], rmsV=[],rmsN=[],rmsT=[], dlV=[],dlN=[],dlT=[], gbV=[],gbN=[],gbT=[];

    const buildOrientedBox = (v, n, t, cx, cy, cz, hx, hy, hz, yawDeg, pitchDeg) => {
      const yR = (yawDeg || 0) * Math.PI / 180, pR = (pitchDeg || 0) * Math.PI / 180;
      const cyw = Math.cos(yR), syw = Math.sin(yR), cpt = Math.cos(pR), spt = Math.sin(pR);
      const rot = (x, y, z) => {
        const x1 = x * cpt - z * spt, z1 = x * spt + z * cpt;
        return [cx + x1 * cyw - y * syw, cy + x1 * syw + y * cyw, cz + z1];
      };
      const rotN = (x, y, z) => {
        const x1 = x * cpt - z * spt, z1 = x * spt + z * cpt;
        return [x1 * cyw - y * syw, x1 * syw + y * cyw, z1];
      };
      const q = (p0,p1,p2,p3,nr) => {
        const b = v.length / 3;
        v.push(...rot(...p0), ...rot(...p1), ...rot(...p2), ...rot(...p3));
        const nn = rotN(...nr);
        for (let k=0;k<4;k++) n.push(...nn);
        t.push(b,b+1,b+2, b,b+2,b+3);
      };
      q([hx,-hy,-hz],[hx,hy,-hz],[hx,hy,hz],[hx,-hy,hz],[1,0,0]);
      q([-hx,hy,-hz],[-hx,-hy,-hz],[-hx,-hy,hz],[-hx,hy,hz],[-1,0,0]);
      q([-hx,-hy,-hz],[hx,-hy,-hz],[hx,-hy,hz],[-hx,-hy,hz],[0,-1,0]);
      q([hx,hy,-hz],[-hx,hy,-hz],[-hx,hy,hz],[hx,hy,hz],[0,1,0]);
      q([-hx,-hy,hz],[hx,-hy,hz],[hx,hy,hz],[-hx,hy,hz],[0,0,1]);
      q([-hx,hy,-hz],[hx,hy,-hz],[hx,-hy,-hz],[-hx,-hy,-hz],[0,0,-1]);
    };

    const pushQuad = (vA, nA, tA, a0, a1, a2, a3) => {
      const b = vA.length / 3; vA.push(...a0, ...a1, ...a2, ...a3);
      for (let k=0; k<4; k++) nA.push(0,0,1);
      tA.push(b,b+1,b+2, b,b+2,b+3);
    };

    for (const s of streets) {
      const hw = s.halfWidth;
      if (s.axis === 'x') {
        pushQuad(rV,rN,rT, [s.min, s.coord-hw, 0.015], [s.max, s.coord-hw, 0.015], [s.max, s.coord+hw, 0.015], [s.min, s.coord+hw, 0.015]);
        if (s.isRunway) {
          // Runway threshold piano keys & white edge lines
          for (let ky = -hw + 2; ky <= hw - 2; ky += 3.2) {
            pushQuad(cV,cN,cT, [s.min+6, s.coord+ky-0.8, 0.025], [s.min+22, s.coord+ky-0.8, 0.025], [s.min+22, s.coord+ky+0.8, 0.025], [s.min+6, s.coord+ky+0.8, 0.025]);
            pushQuad(cV,cN,cT, [s.max-22, s.coord+ky-0.8, 0.025], [s.max-6, s.coord+ky-0.8, 0.025], [s.max-6, s.coord+ky+0.8, 0.025], [s.max-22, s.coord+ky+0.8, 0.025]);
          }
          for (let x = s.min + 32; x < s.max - 32; x += 28) {
            pushQuad(dV,dN,dT, [x, s.coord-0.45, 0.025], [x+16, s.coord-0.45, 0.025], [x+16, s.coord+0.45, 0.025], [x, s.coord+0.45, 0.025]);
          }
          pushQuad(dV,dN,dT, [s.min, s.coord-hw+0.6, 0.025], [s.max, s.coord-hw+0.6, 0.025], [s.max, s.coord-hw+1.1, 0.025], [s.min, s.coord-hw+1.1, 0.025]);
          pushQuad(dV,dN,dT, [s.min, s.coord+hw-1.1, 0.025], [s.max, s.coord+hw-1.1, 0.025], [s.max, s.coord+hw-0.6, 0.025], [s.min, s.coord+hw-0.6, 0.025]);
        } else {
          pushQuad(yV,yN,yT, [s.min, s.coord-0.25, 0.024], [s.max, s.coord-0.25, 0.024], [s.max, s.coord-0.08, 0.024], [s.min, s.coord-0.08, 0.024]);
          pushQuad(yV,yN,yT, [s.min, s.coord+0.08, 0.024], [s.max, s.coord+0.08, 0.024], [s.max, s.coord+0.25, 0.024], [s.min, s.coord+0.25, 0.024]);
          for (let x = s.min + 10; x < s.max - 10; x += 14) {
            pushQuad(dV,dN,dT, [x, s.coord-hw*0.5, 0.024], [x+6, s.coord-hw*0.5, 0.024], [x+6, s.coord-hw*0.5+0.16, 0.024], [x, s.coord-hw*0.5+0.16, 0.024]);
            pushQuad(dV,dN,dT, [x, s.coord+hw*0.5, 0.024], [x+6, s.coord+hw*0.5, 0.024], [x+6, s.coord+hw*0.5+0.16, 0.024], [x, s.coord+hw*0.5+0.16, 0.024]);
            if (Math.abs(x) % 56 < 14) {
              buildBoxArrays(lpV, lpN, lpT, x, s.coord - hw - 1.2, 3.4, 0.12, 0.12, 3.4);
              buildBoxArrays(lbV, lbN, lbT, x, s.coord - hw - 0.5, 6.7, 0.35, 0.65, 0.12);
            }
          }
        }
      } else {
        pushQuad(rV,rN,rT, [s.coord-hw, s.min, 0.014], [s.coord+hw, s.min, 0.014], [s.coord+hw, s.max, 0.014], [s.coord-hw, s.max, 0.014]);
        pushQuad(yV,yN,yT, [s.coord-0.25, s.min, 0.023], [s.coord-0.08, s.min, 0.023], [s.coord-0.08, s.max, 0.023], [s.coord-0.25, s.max, 0.023]);
        pushQuad(yV,yN,yT, [s.coord+0.08, s.min, 0.023], [s.coord+0.25, s.min, 0.023], [s.coord+0.25, s.max, 0.023], [s.coord+0.08, s.max, 0.023]);
        for (let y = s.min + 10; y < s.max - 10; y += 14) {
          pushQuad(dV,dN,dT, [s.coord-hw*0.5, y, 0.023], [s.coord-hw*0.5+0.16, y, 0.023], [s.coord-hw*0.5+0.16, y+6, 0.023], [s.coord-hw*0.5, y+6, 0.023]);
          pushQuad(dV,dN,dT, [s.coord+hw*0.5, y, 0.023], [s.coord+hw*0.5+0.16, y, 0.023], [s.coord+hw*0.5+0.16, y+6, 0.023], [s.coord+hw*0.5, y+6, 0.023]);
        }
      }
    }

    // Inter-City Multi-Lane Highways (Via Dutra, Anchieta, Rio-Santos, Bandeirantes, Régis Bittencourt, BR-040, BR-381, BR-050)
    for (const hw of (world.highways || [])) {
      const pts = hw.pts || [], hwW = hw.halfWidth || 12.5;
      for (let i = 0; i + 1 < pts.length; i++) {
        const a = pts[i], b = pts[i + 1];
        const dx = b[0] - a[0], dy = b[1] - a[1], len = Math.hypot(dx, dy);
        if (len < 1) continue;
        const ux = dx / len, uy = dy / len, nx = -uy, ny = ux;
        pushQuad(rV,rN,rT, [a[0]-nx*hwW, a[1]-ny*hwW, 0.016], [b[0]-nx*hwW, b[1]-ny*hwW, 0.016], [b[0]+nx*hwW, b[1]+ny*hwW, 0.016], [a[0]+nx*hwW, a[1]+ny*hwW, 0.016]);
        pushQuad(yV,yN,yT, [a[0]-nx*0.26, a[1]-ny*0.26, 0.025], [b[0]-nx*0.26, b[1]-ny*0.26, 0.025], [b[0]-nx*0.08, b[1]-ny*0.08, 0.025], [a[0]-nx*0.08, a[1]-ny*0.08, 0.025]);
        pushQuad(yV,yN,yT, [a[0]+nx*0.08, a[1]+ny*0.08, 0.025], [b[0]+nx*0.08, b[1]+ny*0.08, 0.025], [b[0]+nx*0.26, b[1]+ny*0.26, 0.025], [a[0]+nx*0.26, a[1]+ny*0.26, 0.025]);
        pushQuad(dV,dN,dT, [a[0]+nx*(hwW-0.7), a[1]+ny*(hwW-0.7), 0.025], [b[0]+nx*(hwW-0.7), b[1]+ny*(hwW-0.7), 0.025], [b[0]+nx*(hwW-0.45), b[1]+ny*(hwW-0.45), 0.025], [a[0]+nx*(hwW-0.45), a[1]+ny*(hwW-0.45), 0.025]);
        pushQuad(dV,dN,dT, [a[0]-nx*(hwW-0.45), a[1]-ny*(hwW-0.45), 0.025], [b[0]-nx*(hwW-0.45), b[1]-ny*(hwW-0.45), 0.025], [b[0]-nx*(hwW-0.7), b[1]-ny*(hwW-0.7), 0.025], [a[0]-nx*(hwW-0.7), a[1]-ny*(hwW-0.7), 0.025]);
        for (let d = 12; d < len - 12; d += 22) {
          const d1 = Math.min(d + 9, len - 4);
          const x0 = a[0] + ux*d, y0 = a[1] + uy*d, x1 = a[0] + ux*d1, y1 = a[1] + uy*d1;
          pushQuad(dV,dN,dT, [x0+nx*(hwW*0.5-0.09), y0+ny*(hwW*0.5-0.09), 0.025], [x1+nx*(hwW*0.5-0.09), y1+ny*(hwW*0.5-0.09), 0.025], [x1+nx*(hwW*0.5+0.09), y1+ny*(hwW*0.5+0.09), 0.025], [x0+nx*(hwW*0.5+0.09), y0+ny*(hwW*0.5+0.09), 0.025]);
          pushQuad(dV,dN,dT, [x0-nx*(hwW*0.5+0.09), y0-ny*(hwW*0.5+0.09), 0.025], [x1-nx*(hwW*0.5+0.09), y1-ny*(hwW*0.5+0.09), 0.025], [x1-nx*(hwW*0.5-0.09), y1-ny*(hwW*0.5-0.09), 0.025], [x0-nx*(hwW*0.5-0.09), y0-ny*(hwW*0.5-0.09), 0.025]);
          if (Math.floor(d / 22) % 4 === 0) {
            const lx = x0 + nx*(hwW + 1.4), ly = y0 + ny*(hwW + 1.4);
            buildBoxArrays(lpV, lpN, lpT, lx, ly, 3.6, 0.14, 0.14, 3.6);
            buildBoxArrays(lbV, lbN, lbT, lx - nx*0.8, ly - ny*0.8, 7.1, 0.4, 0.65, 0.14);
          }
          if (Math.floor(d / 22) % 2 === 0) {
            buildBoxArrays(prpV, prpN, prpT, x0 + nx*(hwW+0.5), y0 + ny*(hwW+0.5), 0.55, 0.45, 0.45, 0.55);
            buildBoxArrays(prpV, prpN, prpT, x0 - nx*(hwW+0.5), y0 - ny*(hwW+0.5), 0.55, 0.45, 0.45, 0.55);
          }
        }
      }
    }

    // Petrol Bunks (Fuel Stations) across Cities & Highways
    for (const pb of (world.petrolBunks || [])) {
      const [bx, by] = pb.pos;
      buildBoxArrays(sV, sN, sT, bx, by, 0.04, 10.5, 7.5, 0.04);
      buildBoxArrays(bpV, bpN, bpT, bx, by, 0.06, 5.2, 3.6, 0.02);
      buildBoxArrays(bcV, bcN, bcT, bx, by, 5.3, 8.8, 5.6, 0.45);
      buildBoxArrays(bsV, bsN, bsT, bx, by, 5.65, 9.0, 5.75, 0.14);
      buildBoxArrays(bsV, bsN, bsT, bx + 9.4, by + 4.8, 4.6, 0.35, 1.4, 2.2);
      for (const px of [-7.5, 7.5]) for (const py of [-4.4, 4.4]) {
        buildBoxArrays(prpV, prpN, prpT, bx + px, by + py, 2.6, 0.24, 0.24, 2.6);
      }
      buildBoxArrays(bpuV, bpuN, bpuT, bx - 2.6, by, 1.15, 0.55, 0.42, 1.15);
      buildBoxArrays(bpuV, bpuN, bpuT, bx + 2.6, by, 1.15, 0.55, 0.42, 1.15);
    }

    // Intersections: Zebra Crosswalks + Traffic Signal Gantries at each Brazil City Hub (full 5x5 SP core + cities)
    for (const hub of (world.cities || [])) {
      const [hcx, hcy] = hub.center, r = hub.gridR;
      const offs = hub.isMainGrid ? [-320, -160, 0, 160, 320] : [-r, 0, r];
      for (const ox of offs) {
        for (const oy of offs) {
          const ix = hcx + ox, iy = hcy + oy;
          for (let k=-6; k<=6; k+=2.2) {
            pushQuad(cV,cN,cT, [ix+12, iy+k-0.4, 0.026], [ix+15.5, iy+k-0.4, 0.026], [ix+15.5, iy+k+0.4, 0.026], [ix+12, iy+k+0.4, 0.026]);
            pushQuad(cV,cN,cT, [ix-15.5, iy+k-0.4, 0.026], [ix-12, iy+k-0.4, 0.026], [ix-12, iy+k+0.4, 0.026], [ix-15.5, iy+k+0.4, 0.026]);
          }
          buildBoxArrays(lpV, lpN, lpT, ix + 11.5, iy - 11.5, 3.1, 0.16, 0.16, 3.1);
          buildBoxArrays(lpV, lpN, lpT, ix + 11.5, iy - 5.5, 6.0, 0.18, 6.0, 0.18);
          buildBoxArrays(sgV, sgN, sgT, ix + 11.5, iy - 4.0, 5.7, 0.22, 0.22, 0.22);
          buildBoxArrays(srV, srN, srT, ix + 11.5, iy - 7.5, 5.7, 0.22, 0.22, 0.22);
        }
      }
    }

    // Highway Tunnels, Bridges, Stunt Ramps, Dealerships, Garages, Parking Lots & Airport Facilities
    for (const tun of (world.tunnels || [])) {
      const [tx, ty] = tun.pos, hl = tun.len * 0.5, hwT = tun.halfW, ht = tun.height;
      buildOrientedBox(tsV, tsN, tsT, tx, ty, ht, hl, hwT + 1.8, 0.9, tun.yawDeg, 0);
      const yR = tun.yawDeg * Math.PI / 180;
      const sx = -Math.sin(yR) * hwT, sy = Math.cos(yR) * hwT;
      buildOrientedBox(tsV, tsN, tsT, tx + sx, ty + sy, ht * 0.5, hl, 1.4, ht * 0.5, tun.yawDeg, 0);
      buildOrientedBox(tsV, tsN, tsT, tx - sx, ty - sy, ht * 0.5, hl, 1.4, ht * 0.5, tun.yawDeg, 0);
      for (let d = -hl + 14; d <= hl - 14; d += 18) {
        buildOrientedBox(tlV, tlN, tlT, tx + Math.cos(yR)*d, ty + Math.sin(yR)*d, ht - 1.1, 2.2, 0.5, 0.15, tun.yawDeg, 0);
      }
    }
    for (const br of (world.bridges || [])) {
      const [bx, by] = br.pos, hl = br.len * 0.5, yR = br.yawDeg * Math.PI / 180;
      const nx = -Math.sin(yR) * br.halfW, ny = Math.cos(yR) * br.halfW;
      buildOrientedBox(brV, brN, brT, bx + nx, by + ny, 1.4, hl, 0.7, 1.4, br.yawDeg, 0);
      buildOrientedBox(brV, brN, brT, bx - nx, by - ny, 1.4, hl, 0.7, 1.4, br.yawDeg, 0);
      buildOrientedBox(brV, brN, brT, bx + nx, by + ny, 16.0, 1.4, 1.4, 16.0, br.yawDeg, 0);
      buildOrientedBox(brV, brN, brT, bx - nx, by - ny, 16.0, 1.4, 1.4, 16.0, br.yawDeg, 0);
      buildOrientedBox(brV, brN, brT, bx, by, 31.0, 1.8, br.halfW + 1.5, 1.2, br.yawDeg, 0);
    }
    for (const rmp of (world.stuntRamps || [])) {
      const ang = Math.atan2(rmp.height, rmp.len) * 180 / Math.PI;
      buildOrientedBox(rmV, rmN, rmT, rmp.pos[0], rmp.pos[1], rmp.height * 0.45, rmp.len * 0.5, rmp.halfW, 0.25, rmp.yawDeg, ang);
      const yR = rmp.yawDeg * Math.PI / 180;
      buildOrientedBox(rmsV, rmsN, rmsT, rmp.pos[0] + Math.cos(yR)*rmp.len*0.44, rmp.pos[1] + Math.sin(yR)*rmp.len*0.44, rmp.height * 0.92, 0.9, rmp.halfW, 0.16, rmp.yawDeg, 0);
    }
    for (const d of (world.dealerships || [])) {
      const [dx, dy] = d.pos;
      buildBoxArrays(sV, sN, sT, dx, dy, 0.05, 14.0, 11.0, 0.05);
      buildBoxArrays(dlV, dlN, dlT, dx, dy + 7.5, 4.0, 12.0, 4.5, 4.0);
      buildBoxArrays(rmsV, rmsN, rmsT, dx, dy + 3.0, 7.6, 11.5, 0.35, 0.5);
    }
    for (const g of (world.garages || [])) {
      const [gx, gy] = g.pos;
      buildBoxArrays(sV, sN, sT, gx, gy, 0.05, 12.0, 10.0, 0.05);
      buildBoxArrays(dlV, dlN, dlT, gx, gy - 6.0, 3.6, 9.5, 4.2, 3.6);
      buildBoxArrays(gbV, gbN, gbT, gx, gy - 1.7, 2.2, 5.2, 0.25, 2.2);
    }
    for (const lot of (world.parkingLots || [])) {
      const [lx, ly] = lot.pos;
      buildBoxArrays(rV, rN, rT, lx, ly, 0.02, 16.0, 12.0, 0.02);
      for (let s = -10; s <= 10; s += 5.0) {
        pushQuad(cV, cN, cT, [lx+s-0.12, ly-8.0, 0.03], [lx+s+0.12, ly-8.0, 0.03], [lx+s+0.12, ly-1.5, 0.03], [lx+s-0.12, ly-1.5, 0.03]);
        buildBoxArrays(prpV, prpN, prpT, lx + s + 2.5, ly - 7.8, 0.14, 1.5, 0.18, 0.14);
      }
    }
    // Multi-Level Parking Buildings & Vehicle Service Centres
    for (const pb of (world.parkingBuildings || [])) {
      const [px, py] = pb.pos;
      for (let fl = 0; fl < pb.levels; fl++) {
        const z = fl * 3.8 + 0.25;
        buildBoxArrays(brV, brN, brT, px, py, z, pb.w * 0.5, pb.d * 0.5, 0.28);
        buildBoxArrays(prpV, prpN, prpT, px, py - pb.d * 0.5 + 0.3, z + 0.55, pb.w * 0.5, 0.18, 0.45);
        buildBoxArrays(prpV, prpN, prpT, px, py + pb.d * 0.5 - 0.3, z + 0.55, pb.w * 0.5, 0.18, 0.45);
        for (const cxOff of [-pb.w * 0.42, 0, pb.w * 0.42]) {
          for (const cyOff of [-pb.d * 0.40, pb.d * 0.40]) {
            buildBoxArrays(brV, brN, brT, px + cxOff, py + cyOff, z + 1.9, 0.45, 0.45, 1.9);
          }
        }
      }
    }
    for (const sc of (world.serviceCentres || [])) {
      const [sx, sy] = sc.pos;
      buildBoxArrays(sV, sN, sT, sx, sy, 0.05, 12.0, 9.5, 0.05);
      buildBoxArrays(bpV, bpN, bpT, sx, sy, 0.07, 4.8, 3.2, 0.02);
      buildBoxArrays(awTV, awTN, awTT, sx, sy + 5.2, 3.6, 10.5, 3.8, 3.6);
      buildBoxArrays(ssnV, ssnN, ssnT, sx, sy + 1.3, 6.2, 6.5, 0.25, 0.65);
    }
    // Guarulhos Airport Terminal, ATC Control Tower & 3 Hangars (around Y = -790)
    buildBoxArrays(lmV, lmN, lmT, -120, -805, 7.5, 85, 16, 7.5);
    buildBoxArrays(lmV, lmN, lmT, 240, -795, 18.0, 4.5, 4.5, 18.0);
    buildBoxArrays(dlV, dlN, dlT, 240, -795, 38.0, 7.2, 7.2, 2.4);
    for (const hx of [-340, 60, 380]) {
      buildBoxArrays(awTV, awTN, awTT, hx, -800, 6.5, 22, 15, 6.5);
    }
    // Render Imported OpenStreetMap Brazil GeoJSON Polylines (if any)
    for (const poly of (world.customRoadPolylines || [])) {
      for (let i = 0; i + 1 < poly.length; i++) {
        const a = poly[i], b = poly[i+1];
        const dx = b[0]-a[0], dy = b[1]-a[1], len = Math.hypot(dx, dy);
        if (len < 0.5) continue;
        const nx = (-dy/len)*6.0, ny = (dx/len)*6.0;
        pushQuad(rV,rN,rT, [a[0]-nx, a[1]-ny, 0.02], [b[0]-nx, b[1]-ny, 0.02], [b[0]+nx, b[1]+ny, 0.02], [a[0]+nx, a[1]+ny, 0.02]);
      }
    }

    const bStyleBuckets = [
      { color: [0.34, 0.44, 0.56, 1], v:[], n:[], t:[] },
      { color: [0.48, 0.43, 0.37, 1], v:[], n:[], t:[] },
      { color: [0.25, 0.31, 0.41, 1], v:[], n:[], t:[] },
      { color: [0.54, 0.34, 0.28, 1], v:[], n:[], t:[] }
    ];

    for (const blk of (world.cityBlocks || [])) {
      buildBoxArrays(sV, sN, sT, blk.cx, blk.cy, 0.07, blk.w*0.5, blk.d*0.5, 0.07);
      buildBoxArrays(pV, pN, pT, blk.cx, blk.cy, 0.12, blk.w*0.46, blk.d*0.46, 0.04);
      if (blk.isPark) {
        for (let tx=-42; tx<=42; tx+=28) {
          for (let ty=-42; ty<=42; ty+=28) {
            buildBoxArrays(trV, trN, trT, blk.cx+tx, blk.cy+ty, 2.0, 0.30, 0.30, 2.0);
            buildConeArrays(lfV, lfN, lfT, blk.cx+tx, blk.cy+ty, 3.1, 3.4, 3.2, 9);
            buildConeArrays(lfV, lfN, lfT, blk.cx+tx, blk.cy+ty, 5.1, 2.4, 2.8, 9);
          }
        }
      } else {
        // Multi-District Architecture + Commercial Shopping Awnings + Sculpted Organic Conical Trees
        for (const b of (blk.buildings || [])) {
          const bk = bStyleBuckets[b.style % bStyleBuckets.length];
          buildBoxArrays(bk.v, bk.n, bk.t, b.cx, b.cy, b.h * 0.5, b.w * 0.5, b.d * 0.5, b.h * 0.5);
          if (b.h > 35) {
            buildBoxArrays(bk.v, bk.n, bk.t, b.cx, b.cy, b.h + 5.5, b.w * 0.34, b.d * 0.34, 5.5);
            buildBoxArrays(lpV, lpN, lpT, b.cx, b.cy, b.h + 15.0, 0.35, 0.35, 4.5);
          }
          if (b.district === 'industrial') {
            buildBoxArrays(awRV, awRN, awRT, b.cx + 18, b.cy, 2.2, 2.4, 5.5, 2.2);
          }
          if (blk.hasShops) {
            const isAmber = Math.abs(Math.round(b.cx + b.cy)) % 2 === 0;
            const aV = isAmber ? awAV : awRV, aN = isAmber ? awAN : awRN, aT = isAmber ? awAT : awRT;
            buildBoxArrays(aV, aN, aT, b.cx, b.cy - b.d * 0.5 - 1.4, 3.4, b.w * 0.42, 1.5, 0.18);
            buildBoxArrays(ssnV, ssnN, ssnT, b.cx, b.cy - b.d * 0.5 - 0.3, 4.6, b.w * 0.32, 0.22, 0.55);
          }
        }
        for (const pxOff of [-38, 0, 38]) {
          for (const pySide of [-blk.d*0.47, blk.d*0.47]) {
            buildBoxArrays(trV, trN, trT, blk.cx + pxOff, blk.cy + pySide, 1.8, 0.22, 0.22, 1.8);
            buildConeArrays(lfV, lfN, lfT, blk.cx + pxOff, blk.cy + pySide, 2.8, 2.3, 2.5, 8);
            buildBoxArrays(prpV, prpN, prpT, blk.cx + pxOff + 5.0, blk.cy + pySide, 0.4, 1.1, 0.45, 0.35);
          }
        }
      }
    }

    // Copacabana Beach & Atlantic Ocean + Pier, Yachts, Palms, Corcovado Cristo Redentor, Sugarloaf, MASP & Brasília Twin Towers
    pushQuad(bhV,bhN,bhT, [1965,-2400,0.008], [2025,-2400,0.008], [2025,2400,0.008], [1965,2400,0.008]);
    pushQuad(ocV,ocN,ocT, [2020,-2800,0.012], [3550,-2800,0.012], [3550,2800,0.012], [2020,2800,0.012]);

    buildBoxArrays(prV, prN, prT, 2070, 350, 0.9, 68, 8.0, 0.25);
    for (let px = 2010; px <= 2130; px += 14) {
      buildBoxArrays(prV, prN, prT, px, 343.5, 0.45, 0.35, 0.35, 0.5);
      buildBoxArrays(prV, prN, prT, px, 356.5, 0.45, 0.35, 0.35, 0.5);
      buildBoxArrays(lbV, lbN, lbT, px, 343.5, 2.3, 0.25, 0.25, 0.25);
    }
    for (const [yx, yy] of [[2100, 220], [2165, 480], [2080, 20], [2130, 660]]) {
      buildBoxArrays(ytV, ytN, ytT, yx, yy, 1.0, 9.5, 2.6, 0.9);
      buildBoxArrays(ytV, ytN, ytT, yx - 1.5, yy, 2.5, 4.8, 1.9, 0.85);
    }
    for (let py = -1100; py <= 1100; py += 36) {
      buildBoxArrays(trV, trN, trT, 1958, py, 4.2, 0.24, 0.24, 4.2);
      for (let a = 0; a < 5; a++) {
        const ang = (a / 5) * Math.PI * 2;
        buildBoxArrays(plV, plN, plT, 1958 + Math.cos(ang)*1.8, py + Math.sin(ang)*1.8, 8.2, 1.8, 0.55, 0.14);
      }
    }
    // Serra do Mar & Amazon Mountain Ring surrounding the 4.8 km Brazil Inter-City Valley
    for (let k = 0; k < 36; k++) {
      const ang = (k / 36) * Math.PI * 2;
      const mx = Math.cos(ang) * 2650 - 150, my = Math.sin(ang) * 2650;
      if (mx > 1940) continue;
      buildConeArrays(mtV, mtN, mtT, mx, my, -0.5, 230 + (k % 3) * 55, 165 + (k % 4) * 45, 10);
    }
    // Rio Landmarks: Corcovado Mountain + Cristo Redentor + Sugarloaf Peak (Pão de Açúcar)
    buildConeArrays(mtV, mtN, mtT, 2065, 720, -0.5, 110, 145, 12);
    buildBoxArrays(lmV, lmN, lmT, 2065, 720, 162, 2.8, 2.8, 17);
    buildBoxArrays(lmV, lmN, lmT, 2065, 720, 172, 2.0, 16.0, 2.0);
    buildConeArrays(mtV, mtN, mtT, 2150, -140, -0.5, 92, 118, 14);
    // São Paulo Av. Paulista MASP Red Museum Portal + Brasília Congress Twin Towers
    buildBoxArrays(awRV, awRN, awRT, 0, -28, 12.0, 18.0, 5.5, 2.6);
    buildBoxArrays(awRV, awRN, awRT, -16, -28, 6.0, 1.4, 5.2, 6.0);
    buildBoxArrays(awRV, awRN, awRT,  16, -28, 6.0, 1.4, 5.2, 6.0);
    buildBoxArrays(lmV, lmN, lmT, -550, 1824, 38.0, 7.0, 5.0, 38.0);
    buildBoxArrays(lmV, lmN, lmT, -550, 1856, 38.0, 7.0, 5.0, 38.0);
    // Elevated Via Dutra Gateway Arch Overpass (east exit of São Paulo)
    buildBoxArrays(brV, brN, brT, 235, 0, 7.6, 4.2, 18.0, 0.6);
    buildBoxArrays(brV, brN, brT, 235, -14, 3.8, 0.9, 0.9, 3.8);
    buildBoxArrays(brV, brN, brT, 235, 14, 3.8, 0.9, 0.9, 3.8);

    cityRoadMesh = rV.length ? uploadMesh({ verts:rV, norms:rN, tris:rT, section:0 }) : null;
    cityDashesMesh = dV.length ? uploadMesh({ verts:dV, norms:dN, tris:dT, section:0 }) : null;
    cityYellowMesh = yV.length ? uploadMesh({ verts:yV, norms:yN, tris:yT, section:0 }) : null;
    cityCrosswalkMesh = cV.length ? uploadMesh({ verts:cV, norms:cN, tris:cT, section:0 }) : null;
    citySidewalkMesh = sV.length ? uploadMesh({ verts:sV, norms:sN, tris:sT, section:0 }) : null;
    cityParkMesh = pV.length ? uploadMesh({ verts:pV, norms:pN, tris:pT, section:0 }) : null;
    cityTreeTrunkMesh = trV.length ? uploadMesh({ verts:trV, norms:trN, tris:trT, section:0 }) : null;
    cityTreeLeafMesh = lfV.length ? uploadMesh({ verts:lfV, norms:lfN, tris:lfT, section:0 }) : null;
    cityLampPoleMesh = lpV.length ? uploadMesh({ verts:lpV, norms:lpN, tris:lpT, section:0 }) : null;
    cityLampBulbMesh = lbV.length ? uploadMesh({ verts:lbV, norms:lbN, tris:lbT, section:0 }) : null;
    signalGreenMesh = sgV.length ? uploadMesh({ verts:sgV, norms:sgN, tris:sgT, section:0 }) : null;
    signalRedMesh = srV.length ? uploadMesh({ verts:srV, norms:srN, tris:srT, section:0 }) : null;
    cityBeachMesh = bhV.length ? uploadMesh({ verts:bhV, norms:bhN, tris:bhT, section:0 }) : null;
    cityOceanMesh = ocV.length ? uploadMesh({ verts:ocV, norms:ocN, tris:ocT, section:0 }) : null;
    cityNeonSignMesh = nsV.length ? uploadMesh({ verts:nsV, norms:nsN, tris:nsT, section:0 }) : null;
    cityMountainMesh = mtV.length ? uploadMesh({ verts:mtV, norms:mtN, tris:mtT, section:0 }) : null;
    cityPierMesh = prV.length ? uploadMesh({ verts:prV, norms:prN, tris:prT, section:0 }) : null;
    cityYachtMesh = ytV.length ? uploadMesh({ verts:ytV, norms:ytN, tris:ytT, section:0 }) : null;
    cityPalmLeafMesh = plV.length ? uploadMesh({ verts:plV, norms:plN, tris:plT, section:0 }) : null;
    cityBridgeMesh = brV.length ? uploadMesh({ verts:brV, norms:brN, tris:brT, section:0 }) : null;
    cityAwningRedMesh = awRV.length ? uploadMesh({ verts:awRV, norms:awRN, tris:awRT, section:0 }) : null;
    cityAwningTealMesh = awTV.length ? uploadMesh({ verts:awTV, norms:awTN, tris:awTT, section:0 }) : null;
    cityAwningAmberMesh = awAV.length ? uploadMesh({ verts:awAV, norms:awAN, tris:awAT, section:0 }) : null;
    cityPropsMesh = prpV.length ? uploadMesh({ verts:prpV, norms:prpN, tris:prpT, section:0 }) : null;
    cityShopSignMesh = ssnV.length ? uploadMesh({ verts:ssnV, norms:ssnN, tris:ssnT, section:0 }) : null;
    cityLandmarkWhiteMesh = lmV.length ? uploadMesh({ verts:lmV, norms:lmN, tris:lmT, section:0 }) : null;
    bunkCanopyMesh = bcV.length ? uploadMesh({ verts:bcV, norms:bcN, tris:bcT, section:0 }) : null;
    bunkSignMesh = bsV.length ? uploadMesh({ verts:bsV, norms:bsN, tris:bsT, section:0 }) : null;
    bunkPadMesh = bpV.length ? uploadMesh({ verts:bpV, norms:bpN, tris:bpT, section:0 }) : null;
    bunkPumpMesh = bpuV.length ? uploadMesh({ verts:bpuV, norms:bpuN, tris:bpuT, section:0 }) : null;
    tunnelShellMesh = tsV.length ? uploadMesh({ verts:tsV, norms:tsN, tris:tsT, section:0 }) : null;
    tunnelLightMesh = tlV.length ? uploadMesh({ verts:tlV, norms:tlN, tris:tlT, section:0 }) : null;
    rampMesh = rmV.length ? uploadMesh({ verts:rmV, norms:rmN, tris:rmT, section:0 }) : null;
    rampSignMesh = rmsV.length ? uploadMesh({ verts:rmsV, norms:rmsN, tris:rmsT, section:0 }) : null;
    dealerMesh = dlV.length ? uploadMesh({ verts:dlV, norms:dlN, tris:dlT, section:0 }) : null;
    garageBeaconMesh = gbV.length ? uploadMesh({ verts:gbV, norms:gbN, tris:gbT, section:0 }) : null;
    buildingGroups = bStyleBuckets.filter(b => b.v.length>0).map(b => ({ color:b.color, mesh:uploadMesh({ verts:b.v, norms:b.n, tris:b.t, section:0 }) }));
    cpMeshes = world.checkpoints || [];
  }

  function drawCharacter(npc) {
    const [nx, ny, nz] = npc.pos;
    const rad = npc.yawDeg * Math.PI / 180;
    const c = Math.cos(rad), s = Math.sin(rad);
    const rotQ = [0, 0, Math.sin(rad * 0.5), Math.cos(rad * 0.5)];
    const stride = Math.sin(npc.walkPhase || 0) * 0.24;
    const drawLimb = (ox, oy, oz, sx, sy, sz, col, em) => {
      const wx = nx + ox * c - oy * s, wy = ny + ox * s + oy * c;
      const m = buildModelMatrixUE([wx, wy, nz + oz], rotQ);
      m[0] *= sx; m[5] *= sy; m[10] *= sz;
      gl.uniformMatrix4fv(uModel, false, m);
      gl.uniform4fv(uColor, col); gl.uniform1f(uMetallic, 0.08); gl.uniform1f(uRoughness, 0.78); gl.uniform1f(uEmissive, em || 0);
      gl.bindVertexArray(unitBoxMesh.vao); gl.drawElements(gl.TRIANGLES, unitBoxMesh.count, unitBoxMesh.idxType, 0);
    };
    const pants = npc.pants || [0.16, 0.19, 0.26, 1];
    const shirt = npc.shirt || [0.85, 0.35, 0.25, 1];
    drawLimb( stride, -0.11, 0.38, 0.15, 0.15, 0.74, pants, 0);
    drawLimb(-stride,  0.11, 0.38, 0.15, 0.15, 0.74, pants, 0);
    drawLimb(0, 0, 1.05, 0.28, 0.44, 0.64, shirt, 0);
    drawLimb(-stride, -0.28, 1.02, 0.13, 0.13, 0.56, shirt, 0);
    drawLimb( stride,  0.28, 1.02, 0.13, 0.13, 0.56, shirt, 0);
    drawLimb(0, 0, 1.52, 0.23, 0.23, 0.25, [0.86, 0.69, 0.56, 1], 0);
    if (npc.role === 'mafia') {
      drawLimb(0, 0, 1.67, 0.36, 0.36, 0.06, [0.08, 0.08, 0.10, 1], 0);
      drawLimb(0.15, 0, 1.12, 0.04, 0.08, 0.35, [0.88, 0.12, 0.14, 1], 0.35);
    } else if (npc.role === 'police') {
      drawLimb(0, 0, 1.67, 0.26, 0.26, 0.10, [0.08, 0.16, 0.42, 1], 0);
      drawLimb(0.15, -0.11, 1.20, 0.03, 0.08, 0.08, [1.0, 0.84, 0.12, 1], 1.1);
    }
  }

  async function refreshVehicleMeshes(target, storeFn) {
    const data = await apiJson('/api/mesh?target=' + target);
    const activeId = latestState && latestState.vehicle ? latestState.vehicle.id : null;
    const custom = (target !== 'remote' && activeId && customGlbChassisByVehicle[activeId]) ? customGlbChassisByVehicle[activeId] : null;
    const compiled = {
      meta: data,
      chassis: custom || data.chassisSections.map(uploadMesh),
      steeringWheel: uploadMesh(data.steeringWheelMesh),
      wheels: data.wheels.map(parts => parts.map(uploadMesh))
    };
    storeFn(compiled);
    loadedMeshVersion = data.meshVersion;
  }

  function drawVehicle(meshSet, posUE, rotQuatUE, wheelStates, steerWheelDeg, app, lighting) {
    if (!meshSet) return;
    gl.uniform1i(uMatMode, 0);
    gl.uniformMatrix4fv(uModel, false, buildModelMatrixUE([posUE[0], posUE[1], 0.025], rotQuatUE));
    gl.uniform4fv(uColor, [0.015, 0.02, 0.035, 0.62]);
    gl.uniform1f(uMetallic, 0); gl.uniform1f(uRoughness, 1); gl.uniform1f(uEmissive, 0);
    gl.bindVertexArray(shadowMesh.vao); gl.drawElements(shadowMesh.idxType, shadowMesh.count, shadowMesh.idxType, 0);

    const carMat = buildModelMatrixUE(posUE, rotQuatUE);
    for (const sec of meshSet.chassis) {
      let col = [0.5,0.5,0.55,1], met = 0.4, rough = 0.4, em = 0.0;
      switch (sec.section) {
        case 0: col = app.paint; met = app.metallic; rough = app.roughness; break;
        case 1: col = [0.03, 0.06, 0.12, 0.42 + app.tint * 0.54]; met = 0.98; rough = 0.03; break;
        case 2: col = [0.11, 0.12, 0.14, 1]; met = 0.2; rough = 0.7; break;
        case 4: col = [0.18, 0.18, 0.22, 1]; met = 0.1; rough = 0.85; break;
        case 5: case 6: col = [0.08, 0.09, 0.11, 1]; met = 0.55; rough = 0.26; break;
        case 7: col = [0.84, 0.86, 0.90, 1]; met = 0.96; rough = 0.10; break;
        case 8:
          col = lighting && lighting.headLow ? [1.1, 1.04, 0.92, 1] : [0.88, 0.92, 0.98, 1];
          em = lighting && lighting.headHigh ? 2.8 : (lighting && lighting.headLow ? 1.8 : 0.35);
          break;
        case 9:
          col = [1.0, 0.07, 0.08, 1];
          em = lighting && lighting.brake ? 2.8 : 0.65;
          break;
        case 10:
          col = [1.0, 0.60, 0.06, 1];
          em = (lighting && (lighting.leftBlink || lighting.rightBlink)) ? 2.2 : 0.12;
          break;
        case 11:
          col = app.neonColor; em = app.neonOn ? 2.1 : 0; break;
      }
      gl.uniformMatrix4fv(uModel, false, carMat);
      gl.uniform4fv(uColor, col); gl.uniform1f(uMetallic, met); gl.uniform1f(uRoughness, rough); gl.uniform1f(uEmissive, em);
      gl.bindVertexArray(sec.vao); gl.drawElements(gl.TRIANGLES, sec.count, sec.idxType, 0);
    }

    const piv = meshSet.meta.steeringWheelPivot;
    const rad = -steerWheelDeg * Math.PI / 180;
    const worldPiv = quatRotateVec(rotQuatUE, piv);
    gl.uniformMatrix4fv(uModel, false, buildModelMatrixUE([posUE[0]+worldPiv[0], posUE[1]+worldPiv[1], posUE[2]+worldPiv[2]], quatMul(rotQuatUE, [Math.sin(rad*0.5),0,0,Math.cos(rad*0.5)])));
    gl.uniform4fv(uColor, [0.16,0.16,0.18,1]); gl.uniform1f(uMetallic, 0.3); gl.uniform1f(uRoughness, 0.5); gl.uniform1f(uEmissive, 0);
    gl.bindVertexArray(meshSet.steeringWheel.vao); gl.drawElements(gl.TRIANGLES, meshSet.steeringWheel.count, meshSet.steeringWheel.idxType, 0);

    const m = meshSet.meta, frontX = m.wheelbase*(1-m.frontWeightBias), rearX = -m.wheelbase*m.frontWeightBias, halfT = m.trackWidth*0.5;
    const localWheels = [[frontX,-halfT,m.tireRadius],[frontX,halfT,m.tireRadius],[rearX,-halfT,m.tireRadius],[rearX,halfT,m.tireRadius]];
    for (let w = 0; w < 4; w++) {
      const ws = wheelStates ? wheelStates[w] : { steer: 0, spin: 0, susp: 0, brakeGlow: 0 };
      const wpOff = quatRotateVec(rotQuatUE, [localWheels[w][0], localWheels[w][1], localWheels[w][2] + (ws.susp || 0)]);
      const steerR = (ws.steer || 0) * Math.PI / 180, spinR = -(ws.spin || 0);
      const wRot = quatMul(rotQuatUE, quatMul([0,0,Math.sin(steerR*0.5),Math.cos(steerR*0.5)], [0,Math.sin(spinR*0.5),0,Math.cos(spinR*0.5)]));
      const wMat = buildModelMatrixUE([posUE[0]+wpOff[0], posUE[1]+wpOff[1], posUE[2]+wpOff[2]], wRot);
      for (const part of meshSet.wheels[w]) {
        let col = [0.08,0.08,0.09,1], met = 0.12, rough = 0.85, em = 0;
        if (part.section === 13) { col = app.rimColor; met = 0.94; rough = 0.14; }
        else if (part.section === 14) {
          const g = ws.brakeGlow || 0;
          col = [app.caliper[0]+g*0.85, app.caliper[1]+g*0.25, app.caliper[2], 1];
          em = g * 1.6; met = 0.72; rough = 0.28;
        }
        gl.uniformMatrix4fv(uModel, false, wMat);
        gl.uniform4fv(uColor, col); gl.uniform1f(uMetallic, met); gl.uniform1f(uRoughness, rough); gl.uniform1f(uEmissive, em);
        gl.bindVertexArray(part.vao); gl.drawElements(gl.TRIANGLES, part.count, part.idxType, 0);
      }
    }
  }

  // ---- Web Audio Synthesizer (Engine, Music, Sirens, Horn, Thunder & Crash) ----
  let audioCtx=null, engineBus=null, musicBus=null, envBus=null;
  let engineOsc=null, engineSub=null, engineGain=null, turboOsc=null, turboGain=null;
  let noiseGain=null, screechOsc=null, screechGain=null, sirenOsc=null, sirenGain=null, hornOsc1=null, hornOsc2=null, hornGain=null;
  let musicNextNote=0, musicStep=0, lastCrashSound=0, lastThunderSound=0, lastAudioGear=1, lastCountdownNum=0, lastRewardIdSeen=0, audioEnabled=false;
  function playUiSfx(kind) {
    if (!audioEnabled || !audioCtx) return;
    const t = audioCtx.currentTime, o = audioCtx.createOscillator(), g = audioCtx.createGain();
    o.type = kind === 'go' || kind === 'reward' ? 'triangle' : 'sine';
    o.frequency.setValueAtTime(kind === 'go' ? 1320 : (kind === 'beep' ? 880 : (kind === 'reward' ? 660 : 520)), t);
    if (kind === 'reward') o.frequency.exponentialRampToValueAtTime(990, t + 0.22);
    const dur = kind === 'reward' ? 0.30 : (kind === 'go' ? 0.26 : 0.08);
    g.gain.setValueAtTime(0.08, t);
    g.gain.exponentialRampToValueAtTime(0.001, t + dur);
    o.connect(g); g.connect(envBus || audioCtx.destination); o.start(t); o.stop(t + dur + 0.02);
  }
  const MUSIC_NOTES = [110, 130.81, 146.83, 164.81, 196.0, 164.81, 146.83, 130.81];

  function applyAudioBusVolumes() {
    if (!audioCtx) return;
    const t = audioCtx.currentTime;
    if (engineBus) engineBus.gain.setTargetAtTime(gfxSettings.engineVol, t, 0.04);
    if (musicBus) musicBus.gain.setTargetAtTime(gfxSettings.musicVol, t, 0.04);
    if (envBus) envBus.gain.setTargetAtTime(gfxSettings.envVol, t, 0.04);
  }
  function triggerNoiseBurst(dur, freq, vol, bus) {
    if (!audioCtx || !bus) return;
    const len = Math.floor(audioCtx.sampleRate * dur);
    const b = audioCtx.createBuffer(1, len, audioCtx.sampleRate), ch = b.getChannelData(0);
    for (let i = 0; i < len; i++) ch[i] = (Math.random()*2-1) * Math.exp(-i / (len * 0.35));
    const src = audioCtx.createBufferSource(); src.buffer = b;
    const flt = audioCtx.createBiquadFilter(); flt.type = 'lowpass'; flt.frequency.value = freq;
    const g = audioCtx.createGain(); g.gain.value = vol;
    src.connect(flt); flt.connect(g); g.connect(bus); src.start();
  }
  function toggleAudio() {
    if (!audioCtx) {
      audioCtx = new (window.AudioContext || window.webkitAudioContext)();
      engineBus = audioCtx.createGain(); engineBus.connect(audioCtx.destination);
      musicBus = audioCtx.createGain(); musicBus.connect(audioCtx.destination);
      envBus = audioCtx.createGain(); envBus.connect(audioCtx.destination);
      applyAudioBusVolumes();

      engineOsc = audioCtx.createOscillator(); engineOsc.type = 'sawtooth';
      engineSub = audioCtx.createOscillator(); engineSub.type = 'triangle';
      const lp = audioCtx.createBiquadFilter(); lp.type = 'lowpass'; lp.frequency.value = 680;
      engineGain = audioCtx.createGain(); engineGain.gain.value = 0;
      engineOsc.connect(lp); engineSub.connect(lp); lp.connect(engineGain); engineGain.connect(engineBus);
      engineOsc.start(); engineSub.start();

      turboOsc = audioCtx.createOscillator(); turboOsc.type = 'sine';
      turboGain = audioCtx.createGain(); turboGain.gain.value = 0;
      turboOsc.connect(turboGain); turboGain.connect(engineBus); turboOsc.start();

      screechOsc = audioCtx.createOscillator(); screechOsc.type = 'sawtooth';
      screechGain = audioCtx.createGain(); screechGain.gain.value = 0;
      screechOsc.connect(screechGain); screechGain.connect(envBus); screechOsc.start();

      sirenOsc = audioCtx.createOscillator(); sirenOsc.type = 'triangle';
      sirenGain = audioCtx.createGain(); sirenGain.gain.value = 0;
      sirenOsc.connect(sirenGain); sirenGain.connect(envBus); sirenOsc.start();

      hornOsc1 = audioCtx.createOscillator(); hornOsc1.type = 'sawtooth'; hornOsc1.frequency.value = 415;
      hornOsc2 = audioCtx.createOscillator(); hornOsc2.type = 'sawtooth'; hornOsc2.frequency.value = 523;
      hornGain = audioCtx.createGain(); hornGain.gain.value = 0;
      hornOsc1.connect(hornGain); hornOsc2.connect(hornGain); hornGain.connect(envBus);
      hornOsc1.start(); hornOsc2.start();

      const buf = audioCtx.createBuffer(1, audioCtx.sampleRate*2, audioCtx.sampleRate), ch = buf.getChannelData(0);
      for (let i = 0; i < ch.length; i++) ch[i] = Math.random()*2-1;
      const nSrc = audioCtx.createBufferSource(); nSrc.buffer = buf; nSrc.loop = true;
      noiseGain = audioCtx.createGain(); noiseGain.gain.value = 0;
      nSrc.connect(noiseGain); noiseGain.connect(envBus); nSrc.start();
    }
    audioEnabled = !audioEnabled;
    if (audioEnabled && audioCtx.state === 'suspended') audioCtx.resume();
    if (!audioEnabled && engineGain) {
      engineGain.gain.value = 0; turboGain.gain.value = 0; screechGain.gain.value = 0;
      noiseGain.gain.value = 0; sirenGain.gain.value = 0; hornGain.gain.value = 0;
    }
    document.getElementById('btnAudioToggle').textContent = audioEnabled ? 'AUDIO: ON' : 'AUDIO: OFF';
    document.getElementById('btnAudioToggle').classList.toggle('active', audioEnabled);
  }
  function updateWebAudio(a, isDrive) {
    if (!audioEnabled || !audioCtx || !isDrive) {
      if (engineGain) {
        engineGain.gain.value = 0; turboGain.gain.value = 0; screechGain.gain.value = 0;
        noiseGain.gain.value = 0; sirenGain.gain.value = 0; hornGain.gain.value = 0;
      }
      return;
    }
    const t = audioCtx.currentTime;
    engineOsc.frequency.setTargetAtTime(Math.max(25, a.engineHz), t, 0.02);
    engineSub.frequency.setTargetAtTime(Math.max(15, a.engineHz*0.5), t, 0.02);
    engineGain.gain.setTargetAtTime(a.engineGain*0.16, t, 0.03);
    turboOsc.frequency.setTargetAtTime(a.turboHz, t, 0.03);
    turboGain.gain.setTargetAtTime(a.turboGain*0.04, t, 0.03);
    screechOsc.frequency.setTargetAtTime(1150*a.screechPitch, t, 0.02);
    screechGain.gain.setTargetAtTime(a.screechGain*0.05, t, 0.02);
    noiseGain.gain.setTargetAtTime((a.wind + a.gravel + a.nitro + a.bov*0.5 + a.backfire*0.4)*0.08, t, 0.02);
    // Police Two-Tone Siren
    if (a.siren > 0) {
      const pitch = (Math.floor(performance.now() / 360) % 2 === 0) ? 720 : 940;
      sirenOsc.frequency.setTargetAtTime(pitch, t, 0.03);
      sirenGain.gain.setTargetAtTime(0.055, t, 0.04);
    } else sirenGain.gain.setTargetAtTime(0, t, 0.04);
    // Car Horn
    hornGain.gain.setTargetAtTime(a.horn > 0 ? 0.07 : 0, t, 0.015);
    // Collision Impact Crunch
    if (a.crash > 0.22 && (t - lastCrashSound) > 0.45) {
      lastCrashSound = t;
      triggerNoiseBurst(0.28, 320, Math.min(0.35, a.crash * 0.35), envBus);
    }
    // Gear Shift Click + Hydraulic Brake Pad Tone
    if (latestState && latestState.vehicle) {
      if (latestState.vehicle.gear !== lastAudioGear) {
        lastAudioGear = latestState.vehicle.gear;
        triggerNoiseBurst(0.07, 900, 0.14, engineBus);
      }
      if (latestState.vehicle.brakePressure > 0.45 && latestState.vehicle.speedKmh > 18) {
        screechOsc.frequency.setTargetAtTime(620, t, 0.03);
        screechGain.gain.setTargetAtTime(0.022 * latestState.vehicle.brakePressure, t, 0.03);
      }
    }
    // Thunderstorm Distant Boom
    if (latestState && latestState.weather === 'Thunderstorm' && (t - lastThunderSound) > 9.5 && Math.random() < 0.02) {
      lastThunderSound = t;
      triggerNoiseBurst(1.4, 110, 0.22, envBus);
    }
    // Ambient Synthwave Driving Pulse on Music Bus
    if (t >= musicNextNote && gfxSettings.musicVol > 0.02) {
      musicNextNote = t + 0.42;
      const o = audioCtx.createOscillator(), g = audioCtx.createGain();
      o.type = 'triangle';
      o.frequency.setValueAtTime(MUSIC_NOTES[musicStep % MUSIC_NOTES.length], t);
      g.gain.setValueAtTime(0.035, t);
      g.gain.exponentialRampToValueAtTime(0.001, t + 0.38);
      o.connect(g); g.connect(musicBus); o.start(t); o.stop(t + 0.40);
      musicStep += 1;
    }
  }

  // ---- Input, Modals & UI Wiring ----
  const keys = {}, touchState = { left:false, right:false, gas:false, brake:false, handbrake:false, nitro:false };
  let lookYaw=0, lookPitch=0, isDragging=false, lastMouseX=0, lastMouseY=0, currentScreen='drive';
  const postAction = async payload => apiJson('/api/action', { method:'POST', headers:{'Content-Type':'application/json'}, body:JSON.stringify(payload) });
  const toggleModal = (id, force) => {
    const el = document.getElementById(id);
    if (typeof force === 'boolean') el.classList.toggle('hidden', !force); else el.classList.toggle('hidden');
  };

  window.addEventListener('keydown', e => {
    if (e.code === 'Tab') {
      e.preventDefault();
      if (latestState && latestState.menuActive) postAction({ action: 'closeMenu' });
      else postAction({ action: 'openMenu' });
      return;
    }
    if (keys[e.code]) return; keys[e.code] = true;
    if (e.code === 'KeyM') toggleModal('worldMapModal');
    if (e.code === 'Escape') { toggleModal('worldMapModal', false); toggleModal('raceModesModal', false); toggleModal('missionsModal', false); toggleModal('rankingsModal', false); toggleModal('controlsModal', false); }
    if (e.code === 'KeyF') postAction({ action: 'toggleOnFoot' });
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
    const dx = e.clientX - lastMouseX, dy = e.clientY - lastMouseY; lastMouseX = e.clientX; lastMouseY = e.clientY;
    if (currentScreen === 'garage') postAction({ action:'garageOrbit', dy:dx*0.45, dp:dy*0.35 });
    else { lookYaw = Math.max(-120, Math.min(120, lookYaw + dx*0.35)); lookPitch = Math.max(-25, Math.min(35, lookPitch - dy*0.25)); }
  });
  canvas.addEventListener('wheel', e => { if (currentScreen === 'garage') postAction({ action:'garageZoom', dz:e.deltaY*0.005 }); });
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
    let steer = ((keys['KeyD'] || keys['ArrowRight'] || touchState.right) ? 1 : 0) - ((keys['KeyA'] || keys['ArrowLeft'] || touchState.left) ? 1 : 0);
    let handbrake = !!(keys['Space'] || touchState.handbrake);
    let nitro = !!(keys['ShiftLeft'] || keys['ShiftRight'] || touchState.nitro);
    let horn = !!keys['KeyG'];
    const gps = navigator.getGamepads ? navigator.getGamepads() : [], gp = gps && gps[0];
    if (gp) {
      if (Math.abs(gp.axes[0]) > 0.08) steer = gp.axes[0];
      if (gp.buttons[7] && gp.buttons[7].value > 0.05) throttle = gp.buttons[7].value;
      if (gp.buttons[6] && gp.buttons[6].value > 0.05) brake = gp.buttons[6].value;
      if (gp.buttons[0] && gp.buttons[0].pressed) handbrake = true;
      if (gp.buttons[2] && gp.buttons[2].pressed) nitro = true;
    }
    apiJson('/api/input', { method:'POST', headers:{'Content-Type':'application/json'}, body:JSON.stringify({ throttle, brake, steer, handbrake, nitro, horn, lookYaw, lookPitch }) }).catch(() => {});
  }

  document.getElementById('btnOpenMenu').onclick = () => { playUiSfx('click'); postAction({ action:'openMenu' }); };
  document.getElementById('btnOnFootHud').onclick = () => { playUiSfx('click'); postAction({ action:'toggleOnFoot' }); };
  document.getElementById('menuFreeRoamBtn').onclick = () => { playUiSfx('click'); postAction({ action:'closeMenu' }); };
  document.getElementById('menuNewGameBtn').onclick = () => { playUiSfx('click'); postAction({ action:'newGame' }); };
  document.getElementById('menuStoryBtn').onclick = () => { playUiSfx('click'); postAction({ action:'closeMenu' }); renderStoryMissions(); toggleModal('missionsModal', true); };
  document.getElementById('menuRacesBtn').onclick = () => { playUiSfx('click'); postAction({ action:'closeMenu' }); toggleModal('raceModesModal', true); };
  document.getElementById('menuGarageBtn').onclick = () => { playUiSfx('click'); postAction({ action:'switchScreen', screen:'garage' }); };
  document.getElementById('menuMapBtn').onclick = () => { playUiSfx('click'); postAction({ action:'closeMenu' }); toggleModal('worldMapModal', true); };
  document.getElementById('menuSettingsBtn').onclick = () => { playUiSfx('click'); postAction({ action:'closeMenu' }); toggleModal('controlsModal', true); };
  let confirmResetArm = false;
  document.getElementById('btnResetProgress').onclick = () => {
    const b = document.getElementById('btnResetProgress');
    if (!confirmResetArm) {
      confirmResetArm = true;
      b.textContent = 'CONFIRM ERASE ALL?';
      setTimeout(() => { confirmResetArm = false; b.textContent = 'RESET PROGRESS'; }, 4000);
      return;
    }
    confirmResetArm = false;
    b.textContent = 'RESET PROGRESS';
    postAction({ action: 'resetProgress' });
    toggleModal('controlsModal', false);
  };
  document.getElementById('storyChapterFilter').onchange = () => renderStoryMissions();

  document.getElementById('btnModeDrive').onclick = () => postAction({ action:'switchScreen', screen:'drive' });
  document.getElementById('btnModeGarage').onclick = () => postAction({ action:'switchScreen', screen:'garage' });
  document.getElementById('btnMissions').onclick = () => { renderStoryMissions(); toggleModal('missionsModal', true); };
  document.getElementById('btnCloseMissions').onclick = () => toggleModal('missionsModal', false);
  document.getElementById('btnAbortMission').onclick = () => postAction({ action:'abortMission' });
  document.getElementById('btnClaimReward').onclick = () => postAction({ action:'dismissReward' });
  document.getElementById('btnRaceModes').onclick = () => toggleModal('raceModesModal', true);
  document.getElementById('btnRankings').onclick = () => { renderRankingsTable(); toggleModal('rankingsModal', true); };
  document.getElementById('btnControlsModal').onclick = () => toggleModal('controlsModal', true);
  document.getElementById('btnCloseControls').onclick = () => toggleModal('controlsModal', false);
  document.getElementById('btnEmergencyFuel').onclick = () => postAction({ action:'refuelEmergency' });

  const bindHoldButton = (id, field) => {
    const el = document.getElementById(id);
    if (!el) return;
    el.addEventListener('pointerdown', e => { e.preventDefault(); touchState[field] = true; el.classList.add('active'); });
    const release = () => { touchState[field] = false; el.classList.remove('active'); };
    el.addEventListener('pointerup', release);
    el.addEventListener('pointerleave', release);
    el.addEventListener('pointercancel', release);
  };
  bindHoldButton('btnHoldBrake', 'brake');
  bindHoldButton('btnHoldHandbrake', 'handbrake');

  const DEFAULT_CONTROLS = { steerSensitivity: 0.55, steerLinearity: 1.85, brakePower: 1.22, stabilityAssist: true };
  function loadSavedControls() {
    try { return Object.assign({}, DEFAULT_CONTROLS, JSON.parse(localStorage.getItem('apex_controls_v1') || '{}')); }
    catch (_) { return Object.assign({}, DEFAULT_CONTROLS); }
  }
  function applyControlsToUiAndSim(cfg, push) {
    const elS = document.getElementById('ctrlSteerSens'), elL = document.getElementById('ctrlSteerLin');
    const elB = document.getElementById('ctrlBrakePow'), elSt = document.getElementById('ctrlStability');
    if (elS) { elS.value = cfg.steerSensitivity; document.getElementById('lblCtrlSteerSens').textContent = Number(cfg.steerSensitivity).toFixed(2); }
    if (elL) { elL.value = cfg.steerLinearity; document.getElementById('lblCtrlSteerLin').textContent = Number(cfg.steerLinearity).toFixed(2); }
    if (elB) { elB.value = cfg.brakePower; document.getElementById('lblCtrlBrakePow').textContent = Number(cfg.brakePower).toFixed(2); }
    if (elSt) elSt.checked = !!cfg.stabilityAssist;
    try { localStorage.setItem('apex_controls_v1', JSON.stringify(cfg)); } catch (_) {}
    if (push) postAction(Object.assign({ action: 'setControls' }, cfg));
  }
  const readControlsFromUi = () => ({
    steerSensitivity: parseFloat(document.getElementById('ctrlSteerSens').value),
    steerLinearity: parseFloat(document.getElementById('ctrlSteerLin').value),
    brakePower: parseFloat(document.getElementById('ctrlBrakePow').value),
    stabilityAssist: !!document.getElementById('ctrlStability').checked
  });
  ['ctrlSteerSens', 'ctrlSteerLin', 'ctrlBrakePow', 'ctrlStability'].forEach(id => {
    const el = document.getElementById(id);
    if (el) el.addEventListener('input', () => applyControlsToUiAndSim(readControlsFromUi(), true));
  });
  document.getElementById('btnControlsReset').onclick = () => {
    applyControlsToUiAndSim(Object.assign({}, DEFAULT_CONTROLS), true);
    gfxSettings = { quality: 'High', engineVol: 0.75, musicVol: 0.40, envVol: 0.70 };
    syncSettingsInputs();
  };
  function syncSettingsInputs() {
    const qEl = document.getElementById('settingQuality');
    const eEl = document.getElementById('settingEngineVol'), mEl = document.getElementById('settingMusicVol'), vEl = document.getElementById('settingEnvVol');
    if (qEl) qEl.value = gfxSettings.quality;
    if (eEl) { eEl.value = gfxSettings.engineVol; document.getElementById('lblEngineVol').textContent = Math.round(gfxSettings.engineVol*100); }
    if (mEl) { mEl.value = gfxSettings.musicVol; document.getElementById('lblMusicVol').textContent = Math.round(gfxSettings.musicVol*100); }
    if (vEl) { vEl.value = gfxSettings.envVol; document.getElementById('lblEnvVol').textContent = Math.round(gfxSettings.envVol*100); }
    try { localStorage.setItem('apex_settings_v1', JSON.stringify(gfxSettings)); } catch (_) {}
    applyAudioBusVolumes();
  }
  ['settingQuality', 'settingEngineVol', 'settingMusicVol', 'settingEnvVol'].forEach(id => {
    const el = document.getElementById(id);
    if (!el) return;
    el.addEventListener('input', () => {
      gfxSettings.quality = document.getElementById('settingQuality').value;
      gfxSettings.engineVol = parseFloat(document.getElementById('settingEngineVol').value);
      gfxSettings.musicVol = parseFloat(document.getElementById('settingMusicVol').value);
      gfxSettings.envVol = parseFloat(document.getElementById('settingEnvVol').value);
      syncSettingsInputs();
    });
  });
  syncSettingsInputs();
  document.getElementById('btnCloseRankings').onclick = () => toggleModal('rankingsModal', false);
  document.getElementById('rankSortSelect').onchange = () => renderRankingsTable();
  document.getElementById('rankBrandSelect').onchange = () => renderRankingsTable();
  document.getElementById('sortCarsSelect').onchange = () => renderShowroomList();
  document.getElementById('brandFilterSelect').onchange = () => renderShowroomList();
  document.getElementById('btnViewBrazil').onclick = () => {
    mapViewMode = 'brazil';
    document.getElementById('btnViewBrazil').classList.add('active');
    document.getElementById('btnViewStreets').classList.remove('active');
    renderRegionAndCityList();
  };
  document.getElementById('btnViewStreets').onclick = () => {
    mapViewMode = 'streets';
    document.getElementById('btnViewStreets').classList.add('active');
    document.getElementById('btnViewBrazil').classList.remove('active');
    renderRegionAndCityList();
  };
  document.getElementById('citySearchInput').oninput = () => renderRegionAndCityList();
  const triggerGlbUpload = () => document.getElementById('glbFileInput').click();
  document.getElementById('btnImportGlb').onclick = triggerGlbUpload;
  document.getElementById('btnImportGlbTop').onclick = triggerGlbUpload;
  document.getElementById('glbFileInput').onchange = async e => {
    const f = e.target.files && e.target.files[0];
    if (!f || !window.ApexGlbImporter) return;
    try {
      const buf = await f.arrayBuffer();
      const meta = playerMeshes ? playerMeshes.meta : { wheelbase: 2.70 };
      const secs = window.ApexGlbImporter.parseGlbCar(buf, meta);
      const uploaded = secs.map(uploadMesh);
      const activeId = latestState && latestState.vehicle ? latestState.vehicle.id : 'lambo_huracan_sto';
      customGlbChassisByVehicle[activeId] = uploaded;
      if (playerMeshes) playerMeshes.chassis = uploaded;
      if (garageCarMesh) garageCarMesh.chassis = uploaded;
      document.getElementById('garageMsg').textContent = `Imported Blender model: ${f.name}`;
    } catch (err) {
      document.getElementById('garageMsg').textContent = 'GLB import error: ' + err.message;
    }
    e.target.value = '';
  };
  document.getElementById('btnCloseModes').onclick = () => toggleModal('raceModesModal', false);
  document.getElementById('btnWorldMap').onclick = () => toggleModal('worldMapModal', true);
  document.getElementById('minimapPanel').onclick = () => toggleModal('worldMapModal', true);
  document.getElementById('btnCloseMap').onclick = () => toggleModal('worldMapModal', false);
  document.getElementById('weatherSelect').onchange = e => postAction({ action:'setWeather', weather:e.target.value });
  document.getElementById('timeSelect').onchange = e => postAction({ action:'setTimeOfDay', hour:parseFloat(e.target.value) });
  document.getElementById('btnAudioToggle').onclick = toggleAudio;
  document.getElementById('btnTouchToggle').onclick = () => document.getElementById('touchOverlay').classList.toggle('hidden');
  document.getElementById('btnCamCycle').onclick = () => postAction({ action:'cycleCamera' });
  document.querySelectorAll('.mode-card').forEach(mc => {
    mc.onclick = () => { postAction({ action:'setRaceMode', mode:mc.dataset.mode }); toggleModal('raceModesModal', false); };
  });
  document.getElementById('btnTransMode').onclick = () => postAction({ action:'toggleTrans' });
  document.getElementById('btnShiftDown').onclick = () => postAction({ action:'shiftDown' });
  document.getElementById('btnShiftUp').onclick = () => postAction({ action:'shiftUp' });
  document.getElementById('btnLights').onclick = () => postAction({ action:'toggleHeadlights' });
  document.getElementById('btnLeftInd').onclick = () => postAction({ action:'leftInd' });
  document.getElementById('btnRightInd').onclick = () => postAction({ action:'rightInd' });
  document.getElementById('btnABS').onclick = () => postAction({ action:'toggleABS' });
  document.getElementById('btnTCS').onclick = () => postAction({ action:'toggleTCS' });
  document.getElementById('btnSpeedUnit').onclick = () => postAction({ action:'toggleMph' });
  document.getElementById('btnRepair').onclick = () => postAction({ action:'repair' });
  document.getElementById('btnReset').onclick = () => postAction({ action:'resetTrack' });

  let autoRotate = true, interiorView = false;
  document.getElementById('btnAddCredits').onclick = () => postAction({ action:'garageAddCredits' });
  document.getElementById('btnAutoRotate').onclick = () => { autoRotate=!autoRotate; postAction({ action:'garageTurntable', auto:autoRotate }); document.getElementById('btnAutoRotate').classList.toggle('active', autoRotate); };
  document.getElementById('btnInteriorView').onclick = () => { interiorView=!interiorView; postAction({ action:'garageInterior', enter:interiorView }); document.getElementById('btnInteriorView').classList.toggle('active', interiorView); };
  document.getElementById('btnBuyCar').onclick = async () => { const r = await postAction({ action:'garageBuy' }); document.getElementById('garageMsg').textContent = r.ok ? 'Vehicle purchased!' : (r.msg || 'Purchase failed'); await loadWorld(); };
  document.getElementById('btnDriveCar').onclick = async () => { const r = await postAction({ action:'spawnToTrack' }); if (!r.ok) document.getElementById('garageMsg').textContent = r.msg || 'Own car first'; };
  document.getElementById('compareSelect').onchange = e => postAction({ action:'garageCompare', vehicleId:e.target.value });
  document.querySelectorAll('.tab-btn').forEach(tb => {
    tb.onclick = () => {
      document.querySelectorAll('.tab-btn').forEach(b => b.classList.remove('active')); tb.classList.add('active');
      document.getElementById('tabVisual').classList.toggle('hidden', tb.dataset.tab !== 'visual');
      document.getElementById('tabUpgrades').classList.toggle('hidden', tb.dataset.tab !== 'upgrades');
      document.getElementById('tabTuning').classList.toggle('hidden', tb.dataset.tab !== 'tuning');
    };
  });
  const hexToRgb = hex => [parseInt(hex.slice(1,3),16)/255, parseInt(hex.slice(3,5),16)/255, parseInt(hex.slice(5,7),16)/255];
  const pushPaint = () => { const [r,g,b] = hexToRgb(document.getElementById('paintPicker').value); postAction({ action:'garagePaint', r, g, b, finish:parseFloat(document.getElementById('finishSelect').value) }); };
  document.getElementById('paintPicker').oninput = pushPaint; document.getElementById('finishSelect').onchange = pushPaint;
  const pushPart = async (kind, val) => { const r = await postAction({ action:'garagePart', kind, val:parseFloat(val) }); document.getElementById('garageMsg').textContent = r.ok ? 'Equipped!' : (r.msg || 'Cannot equip'); };
  ['bodyKitSelect','bumperSelect','spoilerSelect','rimSelect','tireSelect','exhaustSelect'].forEach((id, i) => { const kinds=['bodyKit','bumper','spoiler','rim','tire','exhaust']; document.getElementById(id).onchange = e => pushPart(kinds[i], e.target.value); });
  document.querySelectorAll('#tabUpgrades select').forEach(sel => { sel.onchange = e => pushPart(sel.dataset.part, e.target.value); });
  const pushNeon = () => { const [r,g,b] = hexToRgb(document.getElementById('neonPicker').value); postAction({ action:'garageNeon', enabled:document.getElementById('neonCheck').checked, r, g, b }); };
  document.getElementById('neonCheck').onchange = pushNeon; document.getElementById('neonPicker').oninput = pushNeon;
  document.getElementById('tintRange').oninput = e => postAction({ action:'garageTint', tint:parseFloat(e.target.value) });
  const pushTune = () => {
    const ride=parseFloat(document.getElementById('tuneRide').value), camber=parseFloat(document.getElementById('tuneCamber').value);
    const fd=parseFloat(document.getElementById('tuneFinalDrive').value), bb=parseFloat(document.getElementById('tuneBrakeBias').value), dl=parseFloat(document.getElementById('tuneDiffLock').value);
    document.getElementById('lblRide').textContent = ride.toFixed(0); document.getElementById('lblCamber').textContent = camber.toFixed(1);
    document.getElementById('lblFinalDrive').textContent = fd.toFixed(2); document.getElementById('lblBrakeBias').textContent = Math.round(bb*100); document.getElementById('lblDiffLock').textContent = Math.round(dl*100);
    postAction({ action:'garageTune', rideHeightMm:ride, camber, finalDrive:fd, brakeBias:bb, diffLock:dl });
  };
  ['tuneRide','tuneCamber','tuneFinalDrive','tuneBrakeBias','tuneDiffLock'].forEach(id => { document.getElementById(id).oninput = pushTune; });

  const mmCanvas = document.getElementById('minimapCanvas'), mmCtx = mmCanvas.getContext('2d');
  const wmCanvas = document.getElementById('worldMapCanvas'), wmCtx = wmCanvas.getContext('2d');

  document.getElementById('btnImportGeoJson').onclick = () => document.getElementById('geoJsonFileInput').click();
  document.getElementById('geoJsonFileInput').onchange = async e => {
    const f = e.target.files && e.target.files[0];
    if (!f) return;
    try {
      const gj = JSON.parse(await f.text());
      const pts = [];
      (gj.features || []).forEach(ft => {
        if (ft.geometry && ft.geometry.type === 'LineString') pts.push(ft.geometry.coordinates);
      });
      if (!pts.length || !pts[0].length) throw new Error('No LineString roads found in GeoJSON');
      const [lon0, lat0] = pts[0][0];
      const mLat = 111132, mLon = 111320 * Math.cos(lat0 * Math.PI / 180);
      const polylines = pts.slice(0, 300).map(line => line.map(c => [(c[0]-lon0)*mLon, (c[1]-lat0)*mLat]));
      await postAction({ action:'importGeoJsonRoads', polylines });
      await loadWorld();
    } catch (err) {
      alert('GeoJSON import error: ' + err.message);
    }
    e.target.value = '';
  };

  function drawCityMapBase(ctx, W, H, s, isFull) {
    if (isFull && mapViewMode === 'brazil' && brazilMapData && brazilMapData.states) {
      // Render Actual Brazil 27-State Polygons & 5,570 Cities from Kaggle dataset
      ctx.fillStyle = '#061527'; ctx.fillRect(0, 0, W, H);
      const [minLon, minLat, maxLon, maxLat] = brazilMapData.bbox || [-74.0, -33.8, -28.8, 5.3];
      const pad = 26;
      const scale = Math.min((W - pad*2) / (maxLon - minLon), (H - pad*2) / (maxLat - minLat));
      const ox = (W - (maxLon - minLon) * scale) * 0.5;
      const oy = (H - (maxLat - minLat) * scale) * 0.5;
      const toBr = (lon, lat) => [ox + (lon - minLon) * scale, oy + (maxLat - lat) * scale];

      ctx.strokeStyle = 'rgba(56, 189, 248, 0.55)'; ctx.lineWidth = 1.2;
      ctx.fillStyle = 'rgba(20, 66, 54, 0.86)';
      brazilMapData.states.forEach(st => {
        (st.rings || []).forEach(ring => {
          ctx.beginPath();
          ring.forEach((pt, idx) => { const [x, y] = toBr(pt[0], pt[1]); if (idx === 0) ctx.moveTo(x, y); else ctx.lineTo(x, y); });
          ctx.closePath(); ctx.fill(); ctx.stroke();
        });
      });

      // Plot all 5,570 cities + highlight 27 Capitals
      ctx.fillStyle = 'rgba(186, 230, 253, 0.25)';
      (brazilMapData.cities || []).forEach(c => {
        const [x, y] = toBr(c[2], c[1]);
        if (c[3] === 1) return;
        ctx.fillRect(x, y, 1.4, 1.4);
      });
      (brazilMapData.cities || []).forEach(c => {
        if (c[3] !== 1) return;
        const [x, y] = toBr(c[2], c[1]);
        ctx.fillStyle = '#ffd54f'; ctx.beginPath(); ctx.arc(x, y, 4.2, 0, Math.PI*2); ctx.fill();
        ctx.fillStyle = '#f8fafc'; ctx.font = 'bold 10px sans-serif'; ctx.fillText(c[0], x + 6, y + 3);
      });
      ctx.fillStyle = '#7ae9ff'; ctx.font = 'bold 12px sans-serif';
      ctx.fillText('BRAZIL GPS MAP — 5,570 NAVIGABLE CITIES (MAPS TO 7 PLAYABLE 3D HUBS)', 14, 22);
      ctx.fillStyle = '#fde68a'; ctx.font = '11px sans-serif';
      ctx.fillText('★ Gold = Playable 3D City Hubs · Dots = Regional GPS Destinations (Distance Shown)', 14, H - 14);
      return;
    }

    ctx.fillStyle = '#070f1c'; ctx.fillRect(0, 0, W, H);
    const toMap = p => isFull
      ? [W*0.5 + (p[0]/2550)*(W*0.44), H*0.5 - (p[1]/2550)*(H*0.44)]
      : [W*0.5 + ((p[0]-s.vehicle.pos[0])/380)*(W*0.45), H*0.5 - ((p[1]-s.vehicle.pos[1])/380)*(H*0.45)];

    ctx.strokeStyle = 'rgba(56, 189, 248, 0.06)'; ctx.lineWidth = 1;
    for (let g = -2400; g <= 2400; g += 400) {
      const [gx0, gy0] = toMap([g, 2500]), [gx1, gy1] = toMap([g, -2500]);
      ctx.beginPath(); ctx.moveTo(gx0, gy0); ctx.lineTo(gx1, gy1); ctx.stroke();
      const [hx0, hy0] = toMap([-2500, g]), [hx1, hy1] = toMap([2500, g]);
      ctx.beginPath(); ctx.moveTo(hx0, hy0); ctx.lineTo(hx1, hy1); ctx.stroke();
    }

    // Copacabana Beach & Atlantic Ocean on World Map
    const [bx0, by0] = toMap([1965, 2500]), [bx1, by1] = toMap([2025, -2500]);
    ctx.fillStyle = 'rgba(212, 180, 122, 0.45)'; ctx.fillRect(bx0, by0, Math.max(4, bx1 - bx0), by1 - by0);
    const [ox0, oy0] = toMap([2020, 2600]), [ox1, oy1] = toMap([2900, -2600]);
    const oGrad = ctx.createLinearGradient(ox0, 0, ox1, 0);
    oGrad.addColorStop(0, 'rgba(14, 92, 148, 0.85)');
    oGrad.addColorStop(1, 'rgba(8, 44, 84, 0.95)');
    ctx.fillStyle = oGrad; ctx.fillRect(ox0, oy0, ox1 - ox0, oy1 - oy0);

    // City Blocks & Parks across the 7 connected cities
    (worldData.cityBlocks || []).forEach(b => {
      const [x0, y0] = toMap([b.cx - b.w*0.5, b.cy + b.d*0.5]), [x1, y1] = toMap([b.cx + b.w*0.5, b.cy - b.d*0.5]);
      ctx.fillStyle = b.isPark ? 'rgba(20, 96, 58, 0.84)' : 'rgba(18, 42, 46, 0.86)';
      ctx.fillRect(x0, y0, x1 - x0, y1 - y0);
    });

    // Multi-Lane Inter-City Brazilian Highways
    (worldData.highways || []).forEach(hw => {
      if (!hw.pts || hw.pts.length < 2) return;
      ctx.strokeStyle = 'rgba(100, 116, 139, 0.92)';
      ctx.lineWidth = isFull ? 6 : 12;
      ctx.lineCap = 'round'; ctx.lineJoin = 'round';
      ctx.beginPath();
      hw.pts.forEach((pt, idx) => { const [x, y] = toMap(pt); if (idx === 0) ctx.moveTo(x, y); else ctx.lineTo(x, y); });
      ctx.stroke();
      ctx.strokeStyle = 'rgba(250, 204, 21, 0.72)';
      ctx.lineWidth = isFull ? 1.4 : 2;
      ctx.beginPath();
      hw.pts.forEach((pt, idx) => { const [x, y] = toMap(pt); if (idx === 0) ctx.moveTo(x, y); else ctx.lineTo(x, y); });
      ctx.stroke();
    });

    // City Streets & Runway Strips
    (worldData.cityStreets || []).forEach(st => {
      ctx.strokeStyle = st.isRunway ? 'rgba(148, 163, 184, 0.95)' : 'rgba(71, 85, 105, 0.92)';
      ctx.lineWidth = st.isRunway ? (isFull ? 8 : 16) : (isFull ? 3 : 8);
      const a = st.axis === 'x' ? [st.min, st.coord] : [st.coord, st.min], b = st.axis === 'x' ? [st.max, st.coord] : [st.coord, st.max];
      const [ax, ay] = toMap(a), [bx, by] = toMap(b);
      ctx.beginPath(); ctx.moveTo(ax, ay); ctx.lineTo(bx, by); ctx.stroke();
    });

    // Petrol Bunks, Dealerships, Garages & Stunt Ramps on Map
    (worldData.petrolBunks || []).forEach(pb => {
      const [gx, gy] = toMap(pb.pos);
      ctx.fillStyle = '#f59e0b'; ctx.beginPath(); ctx.arc(gx, gy, isFull ? 4.5 : 5, 0, Math.PI*2); ctx.fill();
      ctx.strokeStyle = '#111827'; ctx.lineWidth = 1.2; ctx.stroke();
      if (isFull) { ctx.fillStyle = '#fde68a'; ctx.font = 'bold 9px sans-serif'; ctx.fillText('FUEL', gx + 6, gy + 3); }
    });
    (worldData.dealerships || []).forEach(d => {
      const [dx, dy] = toMap(d.pos);
      ctx.fillStyle = '#38bdf8'; ctx.fillRect(dx - 3.5, dy - 3.5, 7, 7);
      if (isFull) { ctx.fillStyle = '#bae6fd'; ctx.font = 'bold 9px sans-serif'; ctx.fillText('DEALER', dx + 6, dy + 3); }
    });
    (worldData.garages || []).forEach(g => {
      const [gx, gy] = toMap(g.pos);
      ctx.fillStyle = '#10b981'; ctx.fillRect(gx - 3.5, gy - 3.5, 7, 7);
      if (isFull) { ctx.fillStyle = '#a7f3d0'; ctx.font = 'bold 9px sans-serif'; ctx.fillText('GARAGE', gx + 6, gy + 3); }
    });

    const route = (worldData.raceRoutes && worldData.raceRoutes[s.raceMode]) || worldData.centerline || [];
    if (route.length > 1) {
      ctx.strokeStyle = '#38bdf8'; ctx.lineWidth = isFull ? 2.5 : 3.5; ctx.beginPath();
      route.forEach((p, idx) => { const [x,y] = toMap(p); if (idx===0) ctx.moveTo(x,y); else ctx.lineTo(x,y); });
      if (s.raceMode === 'circuit' || s.raceMode === 'drift' || s.raceMode === 'timetrial') ctx.closePath();
      ctx.stroke();
    }
    const [px, py] = toMap(s.vehicle.pos), [cx, cy] = toMap(s.hud.nextCP);
    ctx.save(); ctx.setLineDash([6, 5]); ctx.strokeStyle = '#34d399'; ctx.lineWidth = 2.5;
    ctx.beginPath(); ctx.moveTo(px, py); ctx.lineTo(cx, cy); ctx.stroke(); ctx.restore();

    if (isFull) {
      (worldData.regions || []).forEach(r => {
        const [x,y] = toMap(r.pos);
        ctx.fillStyle = '#ffd54f'; ctx.beginPath(); ctx.arc(x, y, 6.5, 0, Math.PI*2); ctx.fill();
        ctx.strokeStyle = '#0f172a'; ctx.lineWidth = 1.5; ctx.stroke();
        ctx.fillStyle = '#f8fafc'; ctx.font = 'bold 10px sans-serif'; ctx.fillText(r.name, x+9, y+3);
      });
      ctx.fillStyle = '#7ae9ff'; ctx.font = 'bold 12px sans-serif'; ctx.fillText('N ↑ BRASIL HIGHWAYS (4.8 KM)', W - 210, 22);
    }
    (s.traffic || []).forEach(tc => { const [tx, ty] = toMap(tc.pos); ctx.fillStyle = 'rgba(226, 232, 240, 0.55)'; ctx.fillRect(tx-2, ty-2, 4, 4); });
    (s.police || []).forEach(pc => {
      const [rx, ry] = toMap(pc.pos);
      ctx.fillStyle = (Math.floor(performance.now() / 160) % 2 === 0) ? '#ef4444' : '#3b82f6';
      ctx.beginPath(); ctx.arc(rx, ry, 5, 0, Math.PI*2); ctx.fill();
    });
    ctx.fillStyle = '#ffd740'; ctx.beginPath(); ctx.arc(cx, cy, 5, 0, Math.PI*2); ctx.fill();
    (s.opponents || [s.remote]).forEach(op => { const [rx, ry] = toMap(op.pos); ctx.fillStyle = '#ff5252'; ctx.beginPath(); ctx.arc(rx, ry, 4, 0, Math.PI*2); ctx.fill(); });
    ctx.fillStyle = '#00e5ff'; ctx.beginPath(); ctx.arc(px, py, isFull ? 7 : 5.5, 0, Math.PI*2); ctx.fill();
  }

  wmCanvas.addEventListener('click', e => {
    const rect = wmCanvas.getBoundingClientRect();
    const cx = ((e.clientX - rect.left) / rect.width) * wmCanvas.width, cy = ((e.clientY - rect.top) / rect.height) * wmCanvas.height;
    if (mapViewMode === 'brazil' && brazilMapData && brazilMapData.cities) {
      const [minLon, minLat, maxLon, maxLat] = brazilMapData.bbox || [-74.0, -33.8, -28.8, 5.3];
      const pad = 26;
      const scale = Math.min((wmCanvas.width - pad*2) / (maxLon - minLon), (wmCanvas.height - pad*2) / (maxLat - minLat));
      const ox = (wmCanvas.width - (maxLon - minLon) * scale) * 0.5, oy = (wmCanvas.height - (maxLat - minLat) * scale) * 0.5;
      const clickLon = minLon + (cx - ox) / scale, clickLat = maxLat - (cy - oy) / scale;
      let best = null, bestD = 1e9;
      for (const c of brazilMapData.cities) {
        const d = Math.hypot(c[2] - clickLon, c[1] - clickLat);
        if (d < bestD) { bestD = d; best = c; }
      }
      if (best) {
        postAction({ action:'setBrazilCity', city:best[0], lat:best[1], lon:best[2], capital:best[3] });
        toggleModal('worldMapModal', false);
      }
      return;
    }
    const wx = ((cx - wmCanvas.width*0.5)/(wmCanvas.width*0.44))*2550, wy = ((wmCanvas.height*0.5 - cy)/(wmCanvas.height*0.44))*2550;
    postAction({ action:'setGps', pos:[wx, wy, 0] });
  });

  const camNames = ['CHASE', 'CLOSE CHASE', 'COCKPIT', 'HOOD', 'BUMPER', 'CINEMATIC'];
  const modeLabels = { circuit: 'STREET CIRCUIT', sprint: 'CITY SPRINT', drift: 'HARBOR DRIFT', timetrial: 'TIME TRIAL', drag: 'RUNWAY DRAG', freeroam: 'OPEN CITY' };

  function syncUI(s) {
    currentScreen = s.screen;
    document.getElementById('mainMenuOverlay').classList.toggle('hidden', !s.menuActive || s.screen !== 'drive');
    document.getElementById('btnModeDrive').classList.toggle('active', s.screen === 'drive');
    document.getElementById('btnModeGarage').classList.toggle('active', s.screen === 'garage');
    document.getElementById('driveHud').classList.toggle('hidden', s.screen !== 'drive' || s.menuActive);
    document.getElementById('garageUi').classList.toggle('hidden', s.screen !== 'garage');
    document.getElementById('btnOnFootHud').textContent = s.onFoot ? 'BOARD CAR [F]' : 'EXIT/ENTER [F]';
    document.getElementById('activeCarName').textContent = s.onFoot ? 'Rafael Silva (On Foot)' : s.vehicle.name;
    document.getElementById('activeModeBadge').textContent = modeLabels[s.raceMode] || 'STREET CIRCUIT';
    if (s.profileCareer) {
      document.getElementById('careerBadge').textContent = `LVL ${s.profileCareer.level} · $${s.profileCareer.credits.toLocaleString()}`;
      document.getElementById('careerStatsSummary').textContent = `Level ${s.profileCareer.level} (${s.profileCareer.xp}/${s.profileCareer.nextLevelXp} XP) · ${s.profileCareer.wins} Wins · ${(s.completedMissions || []).length}/22 Story`;
      const mc = document.getElementById('menuCareerLine');
      if (mc) mc.textContent = `LVL ${s.profileCareer.level} · $${s.profileCareer.credits.toLocaleString()} · Story ${(s.completedMissions || []).length}/22 · Garages ${(s.ownedGarages || []).length}/4`;
    }
    const iPrompt = document.getElementById('interactPromptHud');
    if (iPrompt) {
      iPrompt.classList.toggle('hidden', !s.interactPrompt || s.menuActive || s.screen !== 'drive');
      if (s.interactPrompt) iPrompt.textContent = s.interactPrompt;
    }
    const dBanner = document.getElementById('dialogueBannerHud');
    if (dBanner) {
      dBanner.classList.toggle('hidden', !s.dialogueBanner || s.menuActive || s.screen !== 'drive');
      if (s.dialogueBanner) {
        document.getElementById('dialogueContact').textContent = s.dialogueBanner.contact;
        document.getElementById('dialogueText').textContent = s.dialogueBanner.text;
      }
    }
    const mBanner = document.getElementById('missionHudBanner');
    if (s.mission && s.screen === 'drive') {
      mBanner.classList.remove('hidden');
      document.getElementById('missionTitle').textContent = s.mission.title;
      const tSec = Math.max(0, Math.ceil(s.mission.timeLeft));
      document.getElementById('missionTimer').textContent = `${String(Math.floor(tSec/60)).padStart(2,'0')}:${String(tSec%60).padStart(2,'0')}`;
      let obj = s.mission.desc, pct = 0;
      const mType = (s.mission.type || '').toUpperCase();
      if (mType.includes('DRIFT')) {
        obj = `${s.mission.desc} (${Math.round(s.mission.driftGained)} / ${s.mission.driftGoal} pts)`;
        pct = Math.min(1, s.mission.driftGained / Math.max(1, s.mission.driftGoal));
      } else if (mType.includes('SPEED')) {
        obj = `${s.mission.desc} (Target: ${s.mission.speedGoal} km/h)`;
        pct = Math.min(1, s.vehicle.speedKmh / Math.max(1, s.mission.speedGoal));
      } else {
        obj = `${s.mission.desc} (CP ${s.mission.step}/${s.mission.totalSteps})`;
        pct = (s.mission.step - 1) / Math.max(1, s.mission.totalSteps);
      }
      document.getElementById('missionObjective').textContent = obj;
      document.getElementById('missionProgressBar').style.width = Math.round(pct * 100) + '%';
    } else {
      mBanner.classList.add('hidden');
    }
    const mcBtn = document.getElementById('menuFreeRoamBtn');
    if (mcBtn) mcBtn.textContent = s.hasExistingSave ? '▶ CONTINUE GAME (RESUME CAREER)' : '▶ ENTER CITY FREE ROAM';
    const cdHud = document.getElementById('raceCountdownHud');
    if (cdHud) {
      const cd = s.raceCountdown || 0;
      if (!s.menuActive && s.screen === 'drive' && !s.mission && s.raceMode !== 'freeroam' && cd > 0) {
        const n = Math.ceil(cd);
        cdHud.classList.remove('hidden', 'go');
        cdHud.textContent = String(n);
        if (n !== lastCountdownNum) { lastCountdownNum = n; playUiSfx('beep'); }
      } else {
        if (lastCountdownNum > 0) {
          lastCountdownNum = 0; playUiSfx('go');
          cdHud.textContent = 'GO!'; cdHud.classList.remove('hidden'); cdHud.classList.add('go');
          setTimeout(() => cdHud.classList.add('hidden'), 800);
        } else cdHud.classList.add('hidden');
      }
    }
    const rToast = document.getElementById('rewardToast');
    if (s.lastReward && s.screen === 'drive') {
      if (s.lastReward.id !== lastRewardIdSeen) { lastRewardIdSeen = s.lastReward.id; playUiSfx('reward'); }
      rToast.classList.remove('hidden');
      document.getElementById('rewardTitle').textContent = s.lastReward.title;
      document.getElementById('rewardCredits').textContent = '+$' + s.lastReward.credits.toLocaleString();
      document.getElementById('rewardXp').textContent = '+' + s.lastReward.xp + ' XP';
      document.getElementById('rewardBreakdown').textContent = s.lastReward.breakdown;
    } else {
      rToast.classList.add('hidden');
    }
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

      const fuelPct = Math.round((s.vehicle.fuel !== undefined ? s.vehicle.fuel : 1) * 100);
      document.getElementById('hudFuelBar').style.width = fuelPct + '%';
      document.getElementById('hudFuelVal').textContent = s.vehicle.refueling ? 'REFUELING' : (fuelPct + '%');
      document.getElementById('hudThrottleBar').style.width = Math.round((s.vehicle.throttleInput || 0) * 100) + '%';
      document.getElementById('hudBrakeBar').style.width = Math.round((s.vehicle.brakePressure || 0) * 100) + '%';
      document.getElementById('hudBrakeState').textContent =
        s.vehicle.gear === -1 ? 'REVERSE' : (s.vehicle.brakePressure > 0.15 ? 'BRAKING' : (s.vehicle.throttleInput > 0.15 ? 'GAS' : 'COAST'));

      const stars = s.wantedStars || 0;
      const wHud = document.getElementById('wantedStarsHud');
      wHud.textContent = '★'.repeat(stars) + '☆'.repeat(Math.max(0, 5 - stars));
      wHud.classList.toggle('hot', stars > 0);
      const wsHud = document.getElementById('wantedStateHud');
      if (wsHud) {
        wsHud.textContent = s.wantedState === 'PURSUIT' ? 'PURSUIT' : (s.wantedState === 'SEARCHING' ? 'EVADING...' : '');
        wsHud.className = 'wanted-state ' + (s.wantedState === 'PURSUIT' ? 'pursuit' : (s.wantedState === 'SEARCHING' ? 'searching' : ''));
      }
      document.getElementById('fuelDistHud').textContent = s.vehicle.refueling ? '⛽ REFUELING...' : `⛽ ${s.nearestBunkDist || 0}m`;
      document.getElementById('btnEmergencyFuel').classList.toggle('active', fuelPct < 25);

      document.getElementById('hudPosition').textContent = s.hud.posText;
      document.getElementById('hudLap').textContent = s.hud.lapText;
      document.getElementById('hudLapTime').textContent = s.hud.lapTime;
      document.getElementById('hudBestTime').textContent = s.hud.bestTime;
      document.getElementById('hudTotalTime').textContent = s.hud.totalTime;
      document.getElementById('hudCheckpoint').textContent = s.hud.cpText;
      document.getElementById('hudCpDist').textContent = Math.round(s.hud.cpDist) + ' m';
      document.getElementById('hudProgressText').textContent = s.hud.progressText;
      document.getElementById('hudProgressBar').style.width = Math.round(s.hud.progress * 100) + '%';

      const rows = s.standings || [];
      document.getElementById('standingsMini').innerHTML = rows.length
        ? rows.slice(0, 4).map((r, i) => `<div style="${r.isPlayer?'color:#7ae9ff;font-weight:800':''}"><span>${i+1}. ${r.isPlayer ? 'You ('+s.vehicle.name+')' : r.name}</span><span>${Math.round(r.spd)} km/h</span></div>`).join('')
        : `<div><span>1. You (${s.vehicle.name})</span><span>${Math.round(s.vehicle.speedKmh)} km/h</span></div>`;

      document.getElementById('btnABS').classList.toggle('active', s.vehicle.absOn);
      document.getElementById('btnTCS').classList.toggle('active', s.vehicle.tcsOn);
      document.getElementById('btnLights').classList.toggle('active', s.vehicle.lighting.headLow);
      document.getElementById('pillABS').classList.toggle('lit', s.vehicle.wheels.some(w => w.abs));
      document.getElementById('pillTCS').classList.toggle('lit', s.vehicle.wheels.some(w => w.tcs));
      document.getElementById('pillDrift').classList.toggle('drift', s.vehicle.drifting);
      document.getElementById('pillDmg').textContent = Math.round(s.vehicle.integrity * 100) + '%';
      document.getElementById('speedLinesOverlay').style.opacity = (s.effects.speedLines * 0.75).toFixed(2);
      if (worldData) {
        drawCityMapBase(mmCtx, mmCanvas.width, mmCanvas.height, s, false);
        if (!document.getElementById('worldMapModal').classList.contains('hidden')) {
          drawCityMapBase(wmCtx, wmCanvas.width, wmCanvas.height, s, true);
        }
      }
    } else {
      const g = s.garage;
      document.getElementById('garageCredits').textContent = '$' + g.credits.toLocaleString();
      document.getElementById('btnBuyCar').textContent = g.owned ? 'OWNED' : 'PURCHASE CAR';
      document.getElementById('btnBuyCar').disabled = g.owned;
      document.getElementById('garageStats').innerHTML =
        `<div>Rank / Tier: <strong>#${g.stats.rank} (${g.stats.tier})</strong></div><div>Brand: <strong>${g.stats.manufacturer}</strong></div>` +
        `<div>Power: <strong>${Math.round(g.stats.hp)} HP</strong></div><div>Power/Wt: <strong>${g.stats.hpPerTon} hp/t</strong></div>` +
        `<div>Top Speed: <strong>${Math.round(g.stats.topSpeed)} km/h</strong></div><div>0-100: <strong>${g.stats.zeroTo100.toFixed(2)}s</strong></div>` +
        `<div>Weight: <strong>${Math.round(g.stats.weight)} kg</strong></div><div>PI Score: <strong>${g.stats.pi}</strong></div>`;
      const c = g.compare, fmtD = (v, u) => `${v>=0?'+':''}${v.toFixed(1)} ${u}`;
      document.getElementById('compareDeltas').innerHTML =
        `HP: ${fmtD(c.hpDelta,'HP')} · Top: ${fmtD(c.topSpeedDelta,'km/h')}<br>0-100: ${fmtD(c.zeroTo100Delta,'s')} · Handling: ${fmtD(c.handlingDelta,'pts')}`;
      document.querySelectorAll('.car-card').forEach(card => card.classList.toggle('selected', card.dataset.id === g.selectedId));
      const pList = document.getElementById('garagePropertiesList');
      if (pList && worldData && worldData.garages) {
        const ownedSet = new Set(s.ownedGarages || ['gar_sp']);
        pList.innerHTML = worldData.garages.map(gar => {
          const own = ownedSet.has(gar.id) || gar.owned;
          return `<div class="prop-item"><span>${gar.name}</span><button class="mini-btn ${own?'active':''}" data-gar="${gar.id}" ${own?'disabled':''}>${own?'OWNED':'$'+gar.price.toLocaleString()}</button></div>`;
        }).join('');
        pList.querySelectorAll('button[data-gar]').forEach(b => {
          b.onclick = async () => { await postAction({ action:'buyGarage', garageId:b.dataset.gar }); };
        });
      }
    }
  }

  function renderStoryMissions() {
    const mGrid = document.getElementById('missionsGrid');
    const achStrip = document.getElementById('achievementsStrip');
    if (!mGrid || !worldData) return;
    const chVal = document.getElementById('storyChapterFilter') ? document.getElementById('storyChapterFilter').value : 'ALL';
    const doneSet = new Set((latestState && latestState.completedMissions) || []);
    const achSet = new Set((latestState && latestState.unlockedAchievements) || []);
    if (achStrip && worldData.achievements) {
      achStrip.innerHTML = worldData.achievements.map(a => `<span class="ach-pill ${achSet.has(a.id)?'unlocked':''}" title="${a.desc}">${achSet.has(a.id)?'✓ ':''}${a.title}</span>`).join('');
    }
    mGrid.innerHTML = '';
    (worldData.missions || []).filter(m => {
      if (chVal === 'ALL') return true;
      const ch = m.chapter || 1, lo = parseInt(chVal, 10);
      return ch >= lo && ch <= lo + 1;
    }).forEach(m => {
      const card = document.createElement('div'); card.className = 'mode-card';
      const done = doneSet.has(m.id);
      card.innerHTML = `<div class="mode-tag">CH ${m.chapter || 1} · ${(m.category || m.type).toUpperCase()} · ${m.contact || 'Dispatch'} ${done?'· ✓ COMPLETED':''}</div><h3>${m.title}</h3><p>${m.desc}</p><div class="mission-reward-line">+$${m.rewardCredits.toLocaleString()} · +${m.rewardXp} XP</div>`;
      card.onclick = () => { postAction({ action:'startMission', missionId:m.id }); toggleModal('missionsModal', false); };
      mGrid.appendChild(card);
    });
  }
  function getFilteredSortedCatalog(sortBy, brand) {
    if (!worldData || !worldData.catalog) return [];
    let list = worldData.catalog.slice();
    if (brand && brand !== 'ALL') list = list.filter(v => v.manufacturer === brand);
    if (sortBy === 'topSpeed') list.sort((a, b) => b.topSpeed - a.topSpeed);
    else if (sortBy === 'hp') list.sort((a, b) => b.hp - a.hp);
    else if (sortBy === 'zeroTo100') list.sort((a, b) => a.zeroTo100 - b.zeroTo100);
    else if (sortBy === 'grip') list.sort((a, b) => b.grip - a.grip);
    else list.sort((a, b) => a.rank - b.rank);
    return list;
  }

  function renderShowroomList() {
    const list = document.getElementById('carList');
    if (!list || !worldData) return;
    const sortBy = document.getElementById('sortCarsSelect') ? document.getElementById('sortCarsSelect').value : 'rank';
    const brand = document.getElementById('brandFilterSelect') ? document.getElementById('brandFilterSelect').value : 'ALL';
    list.innerHTML = '';
    getFilteredSortedCatalog(sortBy, brand).slice(0, 120).forEach(v => {
      const tierCls = v.tier === 'S+' ? 'tier-sp' : (v.tier === 'S' ? 'tier-s' : (v.tier === 'A' ? 'tier-a' : 'tier-b'));
      const div = document.createElement('div'); div.className = 'car-card'; div.dataset.id = v.id;
      const imgHtml = v.thumb ? `<img class="car-thumb" src="${v.thumb}" loading="lazy" alt=""/>` : '';
      div.innerHTML = `<div style="display:flex;align-items:center;">${imgHtml}<div><span class="rank-badge">#${v.rank}</span><span class="tier-pill ${tierCls}">${v.tier}</span> <strong>${v.name}</strong><div class="car-sub">${v.manufacturer} · ${Math.round(v.hp)} HP · ${Math.round(v.topSpeed)} km/h · PI ${v.pi}</div></div></div><div>${v.owned ? 'OWNED' : '$'+v.price.toLocaleString()}</div>`;
      div.onclick = () => postAction({ action:'garageSelect', vehicleId:v.id }); list.appendChild(div);
    });
  }

  function renderRankingsTable() {
    const body = document.getElementById('rankingsBody');
    if (!body || !worldData) return;
    const sortBy = document.getElementById('rankSortSelect').value;
    const brand = document.getElementById('rankBrandSelect').value;
    body.innerHTML = '';
    getFilteredSortedCatalog(sortBy, brand).slice(0, 150).forEach(v => {
      const tierCls = v.tier === 'S+' ? 'tier-sp' : (v.tier === 'S' ? 'tier-s' : (v.tier === 'A' ? 'tier-a' : 'tier-b'));
      const tr = document.createElement('tr');
      const imgHtml = v.thumb ? `<img class="car-thumb" src="${v.thumb}" loading="lazy" style="vertical-align:middle;" alt=""/>` : '';
      tr.innerHTML = `<td><strong>#${v.rank}</strong></td><td><span class="tier-pill ${tierCls}">${v.tier}</span></td><td>${imgHtml}<strong>${v.name}</strong></td><td>${v.manufacturer}</td><td>${Math.round(v.hp)}</td><td>${Math.round(v.topSpeed)} km/h</td><td>${v.zeroTo100.toFixed(2)}s</td><td>${v.hpPerTon}</td><td><strong>${v.pi}</strong></td><td><button class="mini-btn">${v.owned ? 'DRIVE' : 'VIEW'}</button></td>`;
      tr.querySelector('button').onclick = async () => {
        await postAction({ action:'garageSelect', vehicleId:v.id });
        if (v.owned) await postAction({ action:'spawnToTrack' });
        else await postAction({ action:'switchScreen', screen:'garage' });
        toggleModal('rankingsModal', false);
      };
      body.appendChild(tr);
    });
  }

  function renderRegionAndCityList() {
    const regList = document.getElementById('regionList');
    if (!regList || !worldData) return;
    const q = (document.getElementById('citySearchInput') ? document.getElementById('citySearchInput').value : '').trim().toLowerCase();
    regList.innerHTML = '';
    if (mapViewMode === 'brazil' && brazilMapData && brazilMapData.cities) {
      const matches = q
        ? brazilMapData.cities.filter(c => c[0].toLowerCase().includes(q)).slice(0, 45)
        : brazilMapData.cities.filter(c => c[3] === 1).concat(brazilMapData.cities.slice(0, 15)).slice(0, 40);
      matches.forEach(c => {
        const isPlayableHub = /São Paulo|Rio de Janeiro|Campinas|Santos|Curitiba|Belo Horizonte|Brasília/i.test(c[0]);
        const dKm = Math.round(Math.hypot(c[2] - (-46.63), c[1] - (-23.55)) * 111);
        const item = document.createElement('div'); item.className = 'region-item';
        item.innerHTML = `<strong>${c[0]}${c[3]===1?' ★ Capital':''}</strong><small>${isPlayableHub ? '★ PLAYABLE 3D CITY HUB' : 'GPS Destination'} · ~${dKm} km</small><div class="region-btns"><button class="mini-btn active">Set GPS Route</button></div>`;
        item.querySelector('button').onclick = () => {
          postAction({ action:'setBrazilCity', city:c[0], lat:c[1], lon:c[2], capital:c[3] });
          toggleModal('worldMapModal', false);
        };
        regList.appendChild(item);
      });
    } else {
      (worldData.regions || []).forEach(r => {
        const item = document.createElement('div'); item.className = 'region-item';
        item.innerHTML = `<strong>${r.name}</strong><small>${r.type} — ${r.desc}</small><div class="region-btns"></div>`;
        const btns = item.querySelector('.region-btns');
        const gpsBtn = document.createElement('button'); gpsBtn.className = 'mini-btn active'; gpsBtn.textContent = 'Set GPS Route';
        gpsBtn.onclick = () => { postAction({ action:'setGps', pos:r.pos }); toggleModal('worldMapModal', false); };
        btns.appendChild(gpsBtn); regList.appendChild(item);
      });
    }
  }

  async function loadWorld() {
    try {
      const [kCars, bMap] = await Promise.all([
        fetch('/data/kaggle_cars.json').then(r => r.ok ? r.json() : null).catch(() => null),
        fetch('/data/brazil_map.json').then(r => r.ok ? r.json() : null).catch(() => null)
      ]);
      if (bMap) brazilMapData = bMap;
      if (kCars && window.ApexStandaloneSim && window.ApexStandaloneSim.loadKaggleCatalog) {
        window.ApexStandaloneSim.loadKaggleCatalog(kCars);
      }
    } catch (_) {}
    worldData = await apiJson('/api/world');
    buildCityMeshes(worldData);
    applyControlsToUiAndSim(loadSavedControls(), true);
    // Populate all 42+ Manufacturers dynamically into filter dropdowns
    const brands = Array.from(new Set((worldData.catalog || []).map(v => v.manufacturer))).sort();
    ['brandFilterSelect', 'rankBrandSelect'].forEach(id => {
      const sel = document.getElementById(id);
      if (!sel) return;
      sel.innerHTML = '<option value="ALL">All Manufacturers (' + brands.length + ')</option>';
      brands.forEach(b => { const o = document.createElement('option'); o.value = b; o.textContent = b; sel.appendChild(o); });
    });
    renderShowroomList();
    renderRankingsTable();
    renderRegionAndCityList();
    const cmpSel = document.getElementById('compareSelect');
    cmpSel.innerHTML = '';
    worldData.catalog.slice(0, 60).forEach(v => {
      const opt = document.createElement('option'); opt.value = v.id; opt.textContent = `#${v.rank} ${v.name}`; cmpSel.appendChild(opt);
    });
    renderStoryMissions();
  }

  let latestState = null, stateFetchInFlight = false;
  async function pollState() {
    if (stateFetchInFlight) return; stateFetchInFlight = true;
    try {
      const s = await apiJson('/api/state');
      latestState = s;
      if (s.meshVersion !== loadedMeshVersion) {
        await refreshVehicleMeshes('player', m => { playerMeshes = m; });
        await refreshVehicleMeshes('garage', m => { garageCarMesh = m; });
        if (!remoteMeshes) await refreshVehicleMeshes('remote', m => { remoteMeshes = m; });
      }
      if (s.vehicle && s.vehicle.wheels) {
        s.vehicle.wheels.forEach((w, idx) => {
          if (w.smoke > 5 && smokeParticles.length < 120) {
            smokeParticles.push({ pos:[s.vehicle.pos[0], s.vehicle.pos[1], 0.30], life:1.0, size:1.4, vx:(Math.random()-0.5)*1.8, vy:(Math.random()-0.5)*1.8, vz:0.9+Math.random()*0.9, col:[0.86,0.89,0.94,0.42] });
          }
          if (w.dust > 5 && dustParticles.length < 100 && idx >= 2) {
            dustParticles.push({ pos:[s.vehicle.pos[0], s.vehicle.pos[1], 0.25], life:1.0, size:1.8, vx:(Math.random()-0.5)*2.2, vy:(Math.random()-0.5)*2.2, vz:0.7+Math.random()*0.7, col:[0.62,0.54,0.42,0.38] });
          }
        });
        if (s.vehicle.integrity < 0.72 && smokeParticles.length < 130 && Math.random() < 0.45) {
          const hood = quatRotateVec(s.vehicle.rot, [1.55, 0, 0.75]);
          smokeParticles.push({ pos:[s.vehicle.pos[0]+hood[0], s.vehicle.pos[1]+hood[1], s.vehicle.pos[2]+hood[2]], life:1.0, size:1.2, vx:(Math.random()-0.5)*1.2, vy:(Math.random()-0.5)*1.2, vz:1.3+Math.random()*0.6, col:[0.22,0.22,0.24,0.52] });
        }
        if (s.vehicle.speedKmh > 120 && airStreaks.length < 40) {
          const side = Math.random() > 0.5 ? 0.9 : -0.9;
          const off = quatRotateVec(s.vehicle.rot, [-2.1, side, 0.55 + Math.random()*0.4]);
          airStreaks.push({ pos:[s.vehicle.pos[0]+off[0], s.vehicle.pos[1]+off[1], s.vehicle.pos[2]+off[2]], rot:s.vehicle.rot, life:1.0 });
        }
        if (((s.vehicle.brakePressure > 0.7 && s.vehicle.speedKmh > 30) || s.vehicle.drifting) && s.vehicle.wheels.some(w => w.smoke > 10)) {
          for (const side of [-0.82, 0.82]) {
            const wp = quatRotateVec(s.vehicle.rot, [-1.35, side, 0.03]);
            skidMarks.push({ pos:[s.vehicle.pos[0]+wp[0], s.vehicle.pos[1]+wp[1], 0.03], rot:s.vehicle.rot });
          }
          while (skidMarks.length > 260) skidMarks.shift();
        }
      }
      syncUI(s);
      updateWebAudio(s.audio, s.screen === 'drive');
    } catch (_) {}
    stateFetchInFlight = false;
  }

  function renderWeatherOverlay(s) {
    const dpr = Math.min(window.devicePixelRatio || 1, 2);
    const w = Math.floor(weatherCanvas.clientWidth * dpr), h = Math.floor(weatherCanvas.clientHeight * dpr);
    if (weatherCanvas.width !== w || weatherCanvas.height !== h) { weatherCanvas.width = w; weatherCanvas.height = h; }
    wCtx.clearRect(0, 0, w, h);
    if (!s || s.screen !== 'drive') return;
    const wp = s.weatherProps || { rain: 0, snow: 0 };
    if (wp.rain > 0) {
      wCtx.strokeStyle = 'rgba(195, 225, 255, 0.34)'; wCtx.lineWidth = 1.2 * dpr;
      for (let i=0; i<Math.min(rainDrops.length, wp.rain); i++) {
        const d = rainDrops[i]; d.y = (d.y + 0.036*d.s) % 1; d.x = (d.x + 0.005) % 1;
        const x = d.x*w, y = d.y*h;
        wCtx.beginPath(); wCtx.moveTo(x, y); wCtx.lineTo(x+4*dpr, y+d.l*dpr); wCtx.stroke();
      }
    } else if (wp.snow > 0) {
      wCtx.fillStyle = 'rgba(242, 248, 255, 0.68)';
      for (let i=0; i<Math.min(rainDrops.length, wp.snow); i++) {
        const d = rainDrops[i]; d.y = (d.y + 0.005*d.s) % 1; d.x = (d.x + Math.sin(d.y*10)*0.0012) % 1;
        wCtx.beginPath(); wCtx.arc(d.x*w, d.y*h, (1.6+d.s)*dpr, 0, Math.PI*2); wCtx.fill();
      }
    }
  }

  function renderSoftParticles(list, camRotQ, dtScale) {
    gl.uniform1i(uMatMode, 3);
    gl.depthMask(false);
    for (let i = list.length - 1; i >= 0; i--) {
      const pt = list[i]; pt.life -= 0.028 * dtScale;
      pt.pos[0] += pt.vx*0.016; pt.pos[1] += pt.vy*0.016; pt.pos[2] += pt.vz*0.016;
      if (pt.life <= 0) { list.splice(i, 1); continue; }
      const m = buildModelMatrixUE(pt.pos, camRotQ), sz = pt.size * (1.8 - pt.life*0.8);
      m[0] *= sz; m[5] *= sz; m[10] *= sz;
      gl.uniformMatrix4fv(uModel, false, m);
      gl.uniform4fv(uColor, [pt.col[0], pt.col[1], pt.col[2], pt.col[3] * pt.life]);
      gl.bindVertexArray(unitBoxMesh.vao); gl.drawElements(gl.TRIANGLES, unitBoxMesh.count, unitBoxMesh.idxType, 0);
    }
    gl.depthMask(true);
  }

  function renderFrame() {
    requestAnimationFrame(renderFrame);
    sendInputFrame();
    pollState();

    const qPreset = QUALITY_PRESETS[gfxSettings.quality] || QUALITY_PRESETS.High;
    const dpr = Math.min(window.devicePixelRatio || 1, qPreset.dprCap);
    const targetW = Math.floor(canvas.clientWidth * dpr), targetH = Math.floor(canvas.clientHeight * dpr);
    if (canvas.width !== targetW || canvas.height !== targetH) { canvas.width = targetW; canvas.height = targetH; }
    if (targetW === 0 || targetH === 0) return;

    ensureFBO(targetW, targetH);

    if (!latestState) return;
    const s = latestState;
    renderWeatherOverlay(s);

    // Render 3D Scene into Offscreen HDR/Bloom FBO
    gl.bindFramebuffer(gl.FRAMEBUFFER, fbo);
    gl.useProgram(prog);
    gl.viewport(0, 0, targetW, targetH);
    gl.enable(gl.DEPTH_TEST); gl.enable(gl.BLEND); gl.blendFunc(gl.SRC_ALPHA, gl.ONE_MINUS_SRC_ALPHA);

    const hr = s.timeOfDay || 15.5;
    const isNight = hr >= 19.5 || hr <= 5.5;
    const isMorning = hr > 5.5 && hr <= 10.5;
    const isSunset = (hr > 17.5 && hr < 19.5) || (hr >= 5.5 && hr <= 7.2);
    const nightF = isNight ? 1.0 : (isSunset ? 0.55 : 0.0);
    const skyCol = s.screen === 'garage' ? [0.05,0.07,0.12] : (isNight ? [0.02,0.04,0.10] : (isSunset ? [0.22,0.16,0.34] : (isMorning ? [0.22,0.52,0.88] : [0.16,0.44,0.84])));
    const horCol = s.screen === 'garage' ? [0.08,0.10,0.16] : (isNight ? [0.05,0.09,0.17] : (isSunset ? [0.88,0.45,0.26] : (isMorning ? [0.70,0.84,0.96] : [0.62,0.78,0.94])));
    const sunDir = isNight ? [-0.35, 0.55, -0.45] : (isSunset ? [0.85, 0.22, -0.50] : (isMorning ? [-0.65, 0.65, 0.38] : [0.55, 0.82, 0.35]));
    const wp = s.weatherProps || { fog: 0.00055, wetness: 0, cloud: 0.35 };

    const aspect = targetW / Math.max(1, targetH);
    const camPosUE = s.screen === 'garage' ? s.garage.camPos : s.camera.pos;
    const camRotQ = s.screen === 'garage' ? s.garage.camRot : s.camera.rot;
    const camFov = s.screen === 'garage' ? s.garage.camFov : s.camera.fov;
    const camEyeGL = ueToGlPos(camPosUE);
    const camFwdUE = quatRotateVec(camRotQ, [1,0,0]);
    const camTargetGL = ueToGlPos([camPosUE[0]+camFwdUE[0]*10, camPosUE[1]+camFwdUE[1]*10, camPosUE[2]+camFwdUE[2]*10]);
    const viewProj = mat4Mul(mat4Perspective(camFov, aspect, 0.15, 6200.0), mat4LookAt(camEyeGL, camTargetGL, [0,1,0]));

    const carPosGL = ueToGlPos(s.vehicle.pos);
    const focusGL = s.screen === 'garage' ? [0, 0, 0] : carPosGL;
    const lLen = Math.hypot(sunDir[0], sunDir[1], sunDir[2]) || 1;
    const lDir = [sunDir[0]/lLen, Math.max(0.25, Math.abs(sunDir[1]/lLen)), sunDir[2]/lLen];
    const lightEye = [focusGL[0] + lDir[0]*160, focusGL[1] + lDir[1]*160, focusGL[2] + lDir[2]*160];
    const sExtent = s.screen === 'garage' ? 9 : 115;
    const lightViewProj = mat4Mul(mat4Ortho(-sExtent, sExtent, -sExtent, sExtent, 10.0, 380.0), mat4LookAt(lightEye, focusGL, [0,1,0]));

    gl.bindFramebuffer(gl.FRAMEBUFFER, shadowFBO);
    gl.viewport(0, 0, SHADOW_RES, SHADOW_RES);
    gl.enable(gl.DEPTH_TEST); gl.disable(gl.BLEND);
    gl.clear(gl.DEPTH_BUFFER_BIT);
    const idMat = new Float32Array([1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1]);
    if (qPreset.shadows) {
      gl.useProgram(shadowProg);
      gl.uniformMatrix4fv(sLightVPLoc, false, lightViewProj);
      const drawShadowMeshes = (meshList, modelMat) => {
        gl.uniformMatrix4fv(sModelLoc, false, modelMat);
        for (const m of meshList) { gl.bindVertexArray(m.vao); gl.drawElements(gl.TRIANGLES, m.count, m.idxType, 0); }
      };
      if (s.screen === 'garage') {
        const tRad = s.garage.turntableYaw * Math.PI / 180, tQuat = [0,0,Math.sin(tRad*0.5),Math.cos(tRad*0.5)];
        if (garageCarMesh) drawShadowMeshes(garageCarMesh.chassis, buildModelMatrixUE([0,0,0.08], tQuat));
      } else {
        if (cityBridgeMesh) drawShadowMeshes([cityBridgeMesh], idMat);
        if (cityPalmLeafMesh) drawShadowMeshes([cityPalmLeafMesh], idMat);
        if (cityTreeLeafMesh) drawShadowMeshes([cityTreeLeafMesh], idMat);
        buildingGroups.forEach(bg => drawShadowMeshes([bg.mesh], idMat));
        if (playerMeshes) drawShadowMeshes(playerMeshes.chassis, buildModelMatrixUE(s.vehicle.pos, s.vehicle.rot));
        if (remoteMeshes) {
          (s.opponents || []).forEach(op => drawShadowMeshes(remoteMeshes.chassis, buildModelMatrixUE(op.pos, op.rot)));
        }
      }
    }

    gl.bindFramebuffer(gl.FRAMEBUFFER, fbo);
    gl.useProgram(prog);
    gl.viewport(0, 0, targetW, targetH);
    gl.enable(gl.DEPTH_TEST); gl.enable(gl.BLEND); gl.blendFunc(gl.SRC_ALPHA, gl.ONE_MINUS_SRC_ALPHA);
    gl.clearColor(horCol[0], horCol[1], horCol[2], 1.0);
    gl.clear(gl.COLOR_BUFFER_BIT | gl.DEPTH_BUFFER_BIT);

    gl.activeTexture(gl.TEXTURE1);
    gl.bindTexture(gl.TEXTURE_2D, shadowTex);
    gl.uniform1i(uShadowMap, 1);
    gl.uniformMatrix4fv(uLightViewProj, false, lightViewProj);
    const carFwdUE = quatRotateVec(s.vehicle.rot, [1,0,0]);
    const carFwdGL = ueToGlPos(carFwdUE);

    gl.uniformMatrix4fv(uViewProj, false, viewProj);
    gl.uniform3fv(uCamPos, camEyeGL);
    gl.uniform3fv(uSunDir, sunDir);
    gl.uniform3fv(uSkyColor, skyCol);
    gl.uniform3fv(uHorizonColor, horCol);
    gl.uniform3fv(uCarPos, carPosGL);
    gl.uniform3fv(uCarFwd, carFwdGL);
    gl.uniform1f(uHeadlightOn, s.screen === 'drive' && s.vehicle.lighting.headLow ? (s.vehicle.lighting.headHigh ? 1.5 : 1.0) : 0.0);
    gl.uniform1f(uBrakeOn, s.screen === 'drive' && s.vehicle.lighting.brake ? 1.0 : 0.0);
    gl.uniform1f(uTimeSec, performance.now() * 0.001);
    gl.uniform1f(uFogDensity, s.screen === 'garage' ? 0.002 : wp.fog);
    gl.uniform1f(uAmbient, isNight ? 0.18 : (isSunset ? 0.25 : 0.34));
    gl.uniform1f(uNightFactor, nightF);
    gl.uniform1f(uCloudCover, wp.cloud || 0.35);
    gl.uniform1f(uAoStrength, s.screen === 'garage' ? 0.3 : qPreset.ao);

    // Sky Dome
    gl.depthMask(false);
    gl.uniform1i(uMatMode, 4);
    gl.uniformMatrix4fv(uModel, false, buildModelMatrixUE(camPosUE, [0,0,0,1]));
    gl.bindVertexArray(skyDomeMesh.vao); gl.drawElements(gl.TRIANGLES, skyDomeMesh.count, skyDomeMesh.idxType, 0);
    gl.depthMask(true);

    if (s.screen === 'garage') {
      gl.uniform1i(uMatMode, 0);
      gl.uniformMatrix4fv(uModel, false, idMat);
      gl.uniform4fv(uColor, [0.11, 0.14, 0.20, 1]); gl.uniform1f(uMetallic, 0.7); gl.uniform1f(uRoughness, 0.20); gl.uniform1f(uEmissive, 0);
      gl.bindVertexArray(floorMesh.vao); gl.drawElements(gl.TRIANGLES, floorMesh.count, floorMesh.idxType, 0);
      const tRad = s.garage.turntableYaw * Math.PI / 180, tQuat = [0,0,Math.sin(tRad*0.5),Math.cos(tRad*0.5)];
      gl.uniformMatrix4fv(uModel, false, buildModelMatrixUE([0,0,0], tQuat));
      gl.uniform4fv(uColor, [0.20, 0.24, 0.32, 1]); gl.uniform1f(uMetallic, 0.88); gl.uniform1f(uRoughness, 0.16);
      gl.bindVertexArray(turntableMesh.vao); gl.drawElements(gl.TRIANGLES, turntableMesh.count, turntableMesh.idxType, 0);
      drawVehicle(garageCarMesh, [0,0,0.08], tQuat, null, 0, s.appearance, { headLow:true, brake:false });
    } else {
      gl.uniform1i(uMatMode, 0);
      gl.uniformMatrix4fv(uModel, false, idMat);
      gl.uniform4fv(uColor, wp.snow > 0 ? [0.80,0.85,0.92,1] : (isNight ? [0.06,0.08,0.10,1] : [0.20,0.22,0.24,1]));
      gl.uniform1f(uMetallic, 0.04); gl.uniform1f(uRoughness, 0.94); gl.uniform1f(uEmissive, 0);
      gl.bindVertexArray(floorMesh.vao); gl.drawElements(gl.TRIANGLES, floorMesh.count, floorMesh.idxType, 0);

      if (citySidewalkMesh) {
        gl.uniform4fv(uColor, isNight ? [0.16,0.18,0.22,1] : [0.36,0.38,0.40,1]); gl.uniform1f(uRoughness, 0.85);
        gl.bindVertexArray(citySidewalkMesh.vao); gl.drawElements(gl.TRIANGLES, citySidewalkMesh.count, citySidewalkMesh.idxType, 0);
      }
      if (cityParkMesh) {
        gl.uniform4fv(uColor, wp.snow > 0 ? [0.84,0.88,0.94,1] : (isNight ? [0.06,0.16,0.10,1] : [0.14,0.36,0.18,1]));
        gl.uniform1f(uMetallic, 0.0); gl.uniform1f(uRoughness, 0.94);
        gl.bindVertexArray(cityParkMesh.vao); gl.drawElements(gl.TRIANGLES, cityParkMesh.count, cityParkMesh.idxType, 0);
      }
      if (cityTreeTrunkMesh) {
        gl.uniform4fv(uColor, [0.32,0.22,0.14,1]); gl.bindVertexArray(cityTreeTrunkMesh.vao); gl.drawElements(gl.TRIANGLES, cityTreeTrunkMesh.count, cityTreeTrunkMesh.idxType, 0);
        gl.uniform4fv(uColor, wp.snow > 0 ? [0.75,0.84,0.88,1] : [0.15,0.38,0.18,1]); gl.bindVertexArray(cityTreeLeafMesh.vao); gl.drawElements(gl.TRIANGLES, cityTreeLeafMesh.count, cityTreeLeafMesh.idxType, 0);
      }
      if (cityPalmLeafMesh) {
        gl.uniform4fv(uColor, wp.snow > 0 ? [0.72,0.82,0.86,1] : [0.16,0.48,0.18,1]);
        gl.bindVertexArray(cityPalmLeafMesh.vao); gl.drawElements(gl.TRIANGLES, cityPalmLeafMesh.count, cityPalmLeafMesh.idxType, 0);
      }
      if (cityMountainMesh) {
        gl.uniform4fv(uColor, wp.snow > 0 ? [0.70,0.74,0.80,1] : [0.22,0.25,0.22,1]); gl.uniform1f(uMetallic, 0.02); gl.uniform1f(uRoughness, 0.94);
        gl.bindVertexArray(cityMountainMesh.vao); gl.drawElements(gl.TRIANGLES, cityMountainMesh.count, cityMountainMesh.idxType, 0);
      }
      if (cityBeachMesh) {
        gl.uniform4fv(uColor, wp.snow > 0 ? [0.76,0.78,0.80,1] : [0.76,0.66,0.48,1]); gl.uniform1f(uMetallic, 0.02); gl.uniform1f(uRoughness, 0.92);
        gl.bindVertexArray(cityBeachMesh.vao); gl.drawElements(gl.TRIANGLES, cityBeachMesh.count, cityBeachMesh.idxType, 0);
      }
      if (cityOceanMesh) {
        gl.uniform1i(uMatMode, 5);
        gl.uniform4fv(uColor, [0.04,0.20,0.34,1]);
        gl.bindVertexArray(cityOceanMesh.vao); gl.drawElements(gl.TRIANGLES, cityOceanMesh.count, cityOceanMesh.idxType, 0);
        gl.uniform1i(uMatMode, 0);
      }
      if (cityPierMesh) {
        gl.uniform4fv(uColor, [0.42,0.30,0.20,1]); gl.uniform1f(uMetallic, 0.05); gl.uniform1f(uRoughness, 0.86);
        gl.bindVertexArray(cityPierMesh.vao); gl.drawElements(gl.TRIANGLES, cityPierMesh.count, cityPierMesh.idxType, 0);
      }
      if (cityYachtMesh) {
        gl.uniform4fv(uColor, [0.95,0.96,0.98,1]); gl.uniform1f(uMetallic, 0.45); gl.uniform1f(uRoughness, 0.16);
        gl.bindVertexArray(cityYachtMesh.vao); gl.drawElements(gl.TRIANGLES, cityYachtMesh.count, cityYachtMesh.idxType, 0);
      }
      if (cityBridgeMesh) {
        gl.uniform4fv(uColor, [0.34,0.36,0.40,1]); gl.uniform1f(uMetallic, 0.25); gl.uniform1f(uRoughness, 0.65);
        gl.bindVertexArray(cityBridgeMesh.vao); gl.drawElements(gl.TRIANGLES, cityBridgeMesh.count, cityBridgeMesh.idxType, 0);
      }

      if (cityRoadMesh) {
        gl.uniform1i(uMatMode, 2);
        gl.uniform4fv(uColor, wp.wetness > 0.3 ? [0.11,0.13,0.16,1] : [0.17,0.18,0.20,1]);
        gl.uniform1f(uMetallic, wp.wetness * 0.72); gl.uniform1f(uRoughness, 0.78 - wp.wetness * 0.56);
        gl.bindVertexArray(cityRoadMesh.vao); gl.drawElements(gl.TRIANGLES, cityRoadMesh.count, cityRoadMesh.idxType, 0);

        gl.uniform1i(uMatMode, 0); gl.uniform1f(uMetallic, 0); gl.uniform1f(uRoughness, 0.6);
        if (cityDashesMesh) { gl.uniform4fv(uColor, [0.92,0.94,0.96,0.85]); gl.bindVertexArray(cityDashesMesh.vao); gl.drawElements(gl.TRIANGLES, cityDashesMesh.count, cityDashesMesh.idxType, 0); }
        if (cityYellowMesh) { gl.uniform4fv(uColor, [0.95,0.74,0.14,0.95]); gl.bindVertexArray(cityYellowMesh.vao); gl.drawElements(gl.TRIANGLES, cityYellowMesh.count, cityYellowMesh.idxType, 0); }
        if (cityCrosswalkMesh) { gl.uniform4fv(uColor, [0.95,0.96,0.98,0.9]); gl.bindVertexArray(cityCrosswalkMesh.vao); gl.drawElements(gl.TRIANGLES, cityCrosswalkMesh.count, cityCrosswalkMesh.idxType, 0); }
      }

      if (cityLampPoleMesh) {
        gl.uniform4fv(uColor, [0.22,0.25,0.30,1]); gl.uniform1f(uMetallic, 0.7); gl.uniform1f(uRoughness, 0.35); gl.uniform1f(uEmissive, 0);
        gl.bindVertexArray(cityLampPoleMesh.vao); gl.drawElements(gl.TRIANGLES, cityLampPoleMesh.count, cityLampPoleMesh.idxType, 0);
        gl.uniform4fv(uColor, [1.0, 0.88, 0.62, 1]); gl.uniform1f(uEmissive, isNight || isSunset ? 2.5 : 0.15);
        gl.bindVertexArray(cityLampBulbMesh.vao); gl.drawElements(gl.TRIANGLES, cityLampBulbMesh.count, cityLampBulbMesh.idxType, 0);
      }

      if (signalGreenMesh) {
        const ewGreen = s.signalPhase === 'EW';
        gl.uniform4fv(uColor, [0.1, 0.95, 0.4, 1]); gl.uniform1f(uEmissive, ewGreen ? 2.2 : 0.05);
        gl.bindVertexArray(signalGreenMesh.vao); gl.drawElements(gl.TRIANGLES, signalGreenMesh.count, signalGreenMesh.idxType, 0);
        gl.uniform4fv(uColor, [0.98, 0.15, 0.15, 1]); gl.uniform1f(uEmissive, ewGreen ? 0.05 : 2.2);
        gl.bindVertexArray(signalRedMesh.vao); gl.drawElements(gl.TRIANGLES, signalRedMesh.count, signalRedMesh.idxType, 0);
      }

      // Downtown Skyscrapers, Luxury Towers, Residential Homes & Industrial Warehouses (uMatMode = 1)
      gl.uniform1i(uMatMode, 1); gl.uniformMatrix4fv(uModel, false, idMat); gl.uniform1f(uEmissive, 0);
      for (const bg of buildingGroups) {
        gl.uniform4fv(uColor, bg.color); gl.uniform1f(uMetallic, 0.35); gl.uniform1f(uRoughness, 0.45);
        gl.bindVertexArray(bg.mesh.vao); gl.drawElements(gl.TRIANGLES, bg.mesh.count, bg.mesh.idxType, 0);
      }
      gl.uniform1i(uMatMode, 0); gl.uniform1f(uMetallic, 0.15); gl.uniform1f(uRoughness, 0.65); gl.uniform1f(uEmissive, 0);
      if (cityAwningRedMesh) { gl.uniform4fv(uColor, [0.78, 0.16, 0.14, 1]); gl.bindVertexArray(cityAwningRedMesh.vao); gl.drawElements(gl.TRIANGLES, cityAwningRedMesh.count, cityAwningRedMesh.idxType, 0); }
      if (cityAwningTealMesh) { gl.uniform4fv(uColor, [0.18, 0.42, 0.48, 1]); gl.bindVertexArray(cityAwningTealMesh.vao); gl.drawElements(gl.TRIANGLES, cityAwningTealMesh.count, cityAwningTealMesh.idxType, 0); }
      if (cityAwningAmberMesh) { gl.uniform4fv(uColor, [0.92, 0.58, 0.12, 1]); gl.bindVertexArray(cityAwningAmberMesh.vao); gl.drawElements(gl.TRIANGLES, cityAwningAmberMesh.count, cityAwningAmberMesh.idxType, 0); }
      if (cityShopSignMesh) { gl.uniform4fv(uColor, [0.24, 0.88, 1.0, 1]); gl.uniform1f(uEmissive, isNight || isSunset ? 2.1 : 0.85); gl.bindVertexArray(cityShopSignMesh.vao); gl.drawElements(gl.TRIANGLES, cityShopSignMesh.count, cityShopSignMesh.idxType, 0); gl.uniform1f(uEmissive, 0); }
      if (tunnelShellMesh) { gl.uniform4fv(uColor, [0.22, 0.24, 0.27, 1]); gl.uniform1f(uRoughness, 0.85); gl.bindVertexArray(tunnelShellMesh.vao); gl.drawElements(gl.TRIANGLES, tunnelShellMesh.count, tunnelShellMesh.idxType, 0); }
      if (tunnelLightMesh) { gl.uniform4fv(uColor, [1.0, 0.80, 0.35, 1]); gl.uniform1f(uEmissive, 2.4); gl.bindVertexArray(tunnelLightMesh.vao); gl.drawElements(gl.TRIANGLES, tunnelLightMesh.count, tunnelLightMesh.idxType, 0); gl.uniform1f(uEmissive, 0); }
      if (rampMesh) { gl.uniform4fv(uColor, [0.34, 0.36, 0.42, 1]); gl.uniform1f(uMetallic, 0.45); gl.bindVertexArray(rampMesh.vao); gl.drawElements(gl.TRIANGLES, rampMesh.count, rampMesh.idxType, 0); }
      if (rampSignMesh) { gl.uniform4fv(uColor, [0.08, 0.88, 1.0, 1]); gl.uniform1f(uEmissive, 2.1); gl.bindVertexArray(rampSignMesh.vao); gl.drawElements(gl.TRIANGLES, rampSignMesh.count, rampSignMesh.idxType, 0); gl.uniform1f(uEmissive, 0); }
      if (dealerMesh) { gl.uniform1i(uMatMode, 1); gl.uniform4fv(uColor, [0.78, 0.86, 0.94, 1]); gl.bindVertexArray(dealerMesh.vao); gl.drawElements(gl.TRIANGLES, dealerMesh.count, dealerMesh.idxType, 0); gl.uniform1i(uMatMode, 0); }
      if (garageBeaconMesh) { gl.uniform4fv(uColor, [0.08, 0.92, 0.48, 0.88]); gl.uniform1f(uEmissive, 1.8); gl.bindVertexArray(garageBeaconMesh.vao); gl.drawElements(gl.TRIANGLES, garageBeaconMesh.count, garageBeaconMesh.idxType, 0); gl.uniform1f(uEmissive, 0); }
      if (cityLandmarkWhiteMesh) {
        gl.uniform4fv(uColor, [0.92, 0.92, 0.90, 1]); gl.uniform1f(uMetallic, 0.18); gl.uniform1f(uRoughness, 0.42);
        gl.uniform1f(uEmissive, isNight ? 0.55 : 0.05);
        gl.bindVertexArray(cityLandmarkWhiteMesh.vao); gl.drawElements(gl.TRIANGLES, cityLandmarkWhiteMesh.count, cityLandmarkWhiteMesh.idxType, 0);
        gl.uniform1f(uEmissive, 0);
      }
      if (cityPropsMesh) {
        gl.uniform4fv(uColor, [0.46, 0.48, 0.52, 1]); gl.uniform1f(uMetallic, 0.35); gl.uniform1f(uRoughness, 0.55); gl.uniform1f(uEmissive, 0);
        gl.bindVertexArray(cityPropsMesh.vao); gl.drawElements(gl.TRIANGLES, cityPropsMesh.count, cityPropsMesh.idxType, 0);
      }
      if (bunkCanopyMesh) {
        gl.uniform4fv(uColor, [0.92, 0.94, 0.96, 1]); gl.uniform1f(uMetallic, 0.45); gl.uniform1f(uRoughness, 0.25); gl.uniform1f(uEmissive, 0);
        gl.bindVertexArray(bunkCanopyMesh.vao); gl.drawElements(gl.TRIANGLES, bunkCanopyMesh.count, bunkCanopyMesh.idxType, 0);
      }
      if (bunkSignMesh) {
        gl.uniform4fv(uColor, [1.0, 0.65, 0.08, 1]); gl.uniform1f(uEmissive, isNight || isSunset ? 2.4 : 1.1);
        gl.bindVertexArray(bunkSignMesh.vao); gl.drawElements(gl.TRIANGLES, bunkSignMesh.count, bunkSignMesh.idxType, 0);
      }
      if (bunkPadMesh) {
        gl.uniform4fv(uColor, [0.06, 0.90, 0.44, 0.72]); gl.uniform1f(uEmissive, 1.3);
        gl.bindVertexArray(bunkPadMesh.vao); gl.drawElements(gl.TRIANGLES, bunkPadMesh.count, bunkPadMesh.idxType, 0);
      }
      if (bunkPumpMesh) {
        gl.uniform4fv(uColor, [0.85, 0.16, 0.14, 1]); gl.uniform1f(uMetallic, 0.55); gl.uniform1f(uRoughness, 0.28); gl.uniform1f(uEmissive, 0.1);
        gl.bindVertexArray(bunkPumpMesh.vao); gl.drawElements(gl.TRIANGLES, bunkPumpMesh.count, bunkPumpMesh.idxType, 0);
      }
      for (const sk of skidMarks) {
        const sm = buildModelMatrixUE(sk.pos, sk.rot);
        sm[0] *= 0.85; sm[5] *= 0.24; sm[10] *= 0.02;
        gl.uniformMatrix4fv(uModel, false, sm);
        gl.uniform4fv(uColor, [0.04, 0.04, 0.05, 0.68]); gl.uniform1f(uMetallic, 0.02); gl.uniform1f(uRoughness, 0.92); gl.uniform1f(uEmissive, 0);
        gl.bindVertexArray(unitBoxMesh.vao); gl.drawElements(gl.TRIANGLES, unitBoxMesh.count, unitBoxMesh.idxType, 0);
      }
      gl.uniform1f(uEmissive, 0);

      gl.uniform1i(uMatMode, 0);
      for (const cp of cpMeshes) {
        const isNext = Math.hypot(cp.pos[0] - s.hud.nextCP[0], cp.pos[1] - s.hud.nextCP[1]) < 2.0;
        if (!isNext && s.raceMode === 'freeroam') continue;
        const cpMat = buildModelMatrixUE([cp.pos[0], cp.pos[1], isNext ? 2.2 : 1.0], [0,0,0,1]);
        cpMat[0] *= 1.6; cpMat[5] *= isNext ? 4.4 : 2.0; cpMat[10] *= 1.6;
        gl.uniformMatrix4fv(uModel, false, cpMat);
        gl.uniform4fv(uColor, isNext ? [0.0, 0.92, 1.0, 0.65] : [1.0, 0.78, 0.1, 0.18]);
        gl.uniform1f(uEmissive, isNext ? 1.8 : 0.3);
        gl.bindVertexArray(unitBoxMesh.vao); gl.drawElements(gl.TRIANGLES, unitBoxMesh.count, unitBoxMesh.idxType, 0);
      }

      (s.traffic || []).forEach(tc => {
        if (!isInFrustumLOD(tc.pos[0], tc.pos[1], 4, camPosUE, camFwdUE, qPreset.lodDist)) return;
        const tApp = { paint:tc.color, metallic:0.55, roughness:0.25, rimColor:[0.75,0.77,0.80,1], neonOn:false, neonColor:[0,0,0,1], tint:0.45, caliper:[0.4,0.4,0.4] };
        drawVehicle(remoteMeshes, tc.pos, tc.rot, tc.wheels, 0, tApp, { headLow: isNight || isSunset, brake: tc.braking });
      });

      (s.parked || []).forEach(pk => {
        if (!isInFrustumLOD(pk.pos[0], pk.pos[1], 4, camPosUE, camFwdUE, qPreset.lodDist)) return;
        const pApp = { paint:pk.color, metallic:0.75, roughness:0.18, rimColor:[0.82,0.85,0.90,1], neonOn:false, neonColor:[0,0,0,1], tint:0.45, caliper:[0.6,0.2,0.2] };
        drawVehicle(remoteMeshes, pk.pos, pk.rot, pk.wheels, 0, pApp, { headLow: false, brake: false });
      });

      const sirenFlash = (Math.floor(performance.now() / 150) % 2) === 0;
      (s.emergency || []).forEach(em => {
        if (!isInFrustumLOD(em.pos[0], em.pos[1], 4, camPosUE, camFwdUE, qPreset.lodDist)) return;
        const emApp = { paint:[0.96,0.97,0.99,1], metallic:0.6, roughness:0.22, rimColor:[0.8,0.8,0.85,1], neonOn:false, neonColor:[0,0,0,1], tint:0.4, caliper:[0.8,0.1,0.1] };
        drawVehicle(remoteMeshes, em.pos, em.rot, em.wheels, 0, emApp, { headLow: true, brake: false });
        const bo = quatRotateVec(em.rot, [0.1, 0, 1.56]);
        const bm = buildModelMatrixUE([em.pos[0]+bo[0], em.pos[1]+bo[1], em.pos[2]+bo[2]], em.rot);
        bm[0] *= 0.28; bm[5] *= 0.55; bm[10] *= 0.14;
        gl.uniformMatrix4fv(uModel, false, bm);
        gl.uniform4fv(uColor, sirenFlash ? [1.0,0.12,0.12,1] : [1.0,0.95,0.95,1]);
        gl.uniform1f(uEmissive, 2.8);
        gl.bindVertexArray(unitBoxMesh.vao); gl.drawElements(gl.TRIANGLES, unitBoxMesh.count, unitBoxMesh.idxType, 0);
        gl.uniform1f(uEmissive, 0);
      });

      (s.airportVehicles || []).forEach(av => {
        if (!isInFrustumLOD(av.pos[0], av.pos[1], 4, camPosUE, camFwdUE, qPreset.lodDist)) return;
        const avApp = { paint:[0.95,0.72,0.08,1], metallic:0.45, roughness:0.30, rimColor:[0.6,0.6,0.65,1], neonOn:false, neonColor:[0,0,0,1], tint:0.4, caliper:[0.4,0.4,0.4] };
        drawVehicle(remoteMeshes, av.pos, av.rot, av.wheels, 0, avApp, { headLow: true, brake: false });
      });

      (s.opponents || []).forEach(op => {
        const opApp = { paint:op.color, metallic:0.80, roughness:0.15, rimColor:[0.84,0.86,0.90,1], neonOn:false, neonColor:[0,0,0,1], tint:0.4, caliper:[0.9,0.2,0.2] };
        drawVehicle(remoteMeshes, op.pos, op.rot, op.wheels, 0, opApp, { headLow: isNight || isSunset, brake: false });
      });

      (s.police || []).forEach(pc => {
        const polApp = { paint: pc.isSwat ? [0.04,0.05,0.07,1] : [0.07,0.10,0.18,1], metallic:0.86, roughness:0.14, rimColor:[0.86,0.88,0.92,1], neonOn:false, neonColor:[0,0,0,1], tint:0.55, caliper:[0.9,0.15,0.15] };
        drawVehicle(remoteMeshes, pc.pos, pc.rot, pc.wheels, 0, polApp, { headLow: true, brake: false });
        for (const [sideOff, isRed] of [[-0.32, true], [0.32, false]]) {
          const bo = quatRotateVec(pc.rot, [0.05, sideOff, 1.56]);
          const bm = buildModelMatrixUE([pc.pos[0]+bo[0], pc.pos[1]+bo[1], pc.pos[2]+bo[2]], pc.rot);
          bm[0] *= 0.24; bm[5] *= 0.42; bm[10] *= 0.14;
          const lit = (isRed && sirenFlash) || (!isRed && !sirenFlash);
          gl.uniformMatrix4fv(uModel, false, bm);
          gl.uniform4fv(uColor, isRed ? [1.0, 0.1, 0.1, 1] : [0.1, 0.45, 1.0, 1]);
          gl.uniform1f(uEmissive, lit ? 3.4 : 0.2);
          gl.bindVertexArray(unitBoxMesh.vao); gl.drawElements(gl.TRIANGLES, unitBoxMesh.count, unitBoxMesh.idxType, 0);
        }
      });

      (s.npcs || []).forEach(npc => {
        if (isInFrustumLOD(npc.pos[0], npc.pos[1], 2, camPosUE, camFwdUE, Math.min(360, qPreset.lodDist))) drawCharacter(npc);
      });
      if (s.onFoot && s.playerChar) {
        drawCharacter({ pos: s.playerChar.pos, yawDeg: s.playerChar.yawDeg, walkPhase: s.playerChar.walkPhase, role: 'citizen', shirt: [0.08, 0.68, 0.85, 1], pants: [0.12, 0.14, 0.20, 1] });
      }

      const dmgApp = s.vehicle.integrity < 0.72
        ? Object.assign({}, s.appearance, { roughness: Math.min(0.85, s.appearance.roughness + (1 - s.vehicle.integrity) * 0.45) })
        : s.appearance;
      drawVehicle(playerMeshes, s.vehicle.pos, s.vehicle.rot, s.vehicle.wheels, s.vehicle.steerWheelDeg, dmgApp, s.vehicle.lighting);

      renderSoftParticles(smokeParticles, camRotQ, 1.0);
      renderSoftParticles(dustParticles, camRotQ, 1.2);

      gl.uniform1i(uMatMode, 3); gl.depthMask(false);
      for (let i = airStreaks.length - 1; i >= 0; i--) {
        const st = airStreaks[i]; st.life -= 0.08;
        if (st.life <= 0) { airStreaks.splice(i, 1); continue; }
        const m = buildModelMatrixUE(st.pos, st.rot); m[0]*=0.08; m[5]*=0.08; m[10]*=2.4;
        gl.uniformMatrix4fv(uModel, false, m); gl.uniform4fv(uColor, [0.85, 0.94, 1.0, 0.28 * st.life]);
        gl.bindVertexArray(unitBoxMesh.vao); gl.drawElements(gl.TRIANGLES, unitBoxMesh.count, unitBoxMesh.idxType, 0);
      }
      gl.depthMask(true);

      gl.uniform1i(uMatMode, 0);
      if (s.effects.nitroInt > 0.05 && playerMeshes && playerMeshes.meta.exhaustTips) {
        for (const tip of playerMeshes.meta.exhaustTips) {
          const off = quatRotateVec(s.vehicle.rot, [tip[0] - s.effects.nitroLen*0.5, tip[1], tip[2]]);
          const fm = buildModelMatrixUE([s.vehicle.pos[0]+off[0], s.vehicle.pos[1]+off[1], s.vehicle.pos[2]+off[2]], s.vehicle.rot);
          fm[0] *= 0.16; fm[5] *= 0.16; fm[10] *= s.effects.nitroLen;
          gl.uniformMatrix4fv(uModel, false, fm);
          gl.uniform4fv(uColor, [0.22, 0.82, 1.0, 0.90]); gl.uniform1f(uEmissive, 2.8);
          gl.bindVertexArray(unitBoxMesh.vao); gl.drawElements(gl.TRIANGLES, unitBoxMesh.count, unitBoxMesh.idxType, 0);
        }
      }
    }

    // ---- Post-Processing Pass to Default Screen Framebuffer ----
    gl.bindFramebuffer(gl.FRAMEBUFFER, null);
    gl.disable(gl.DEPTH_TEST);
    gl.useProgram(postProg);
    gl.activeTexture(gl.TEXTURE0);
    gl.bindTexture(gl.TEXTURE_2D, fboTex);
    gl.uniform1i(pTexLoc, 0);
    gl.uniform2f(pTexelLoc, 1.0 / targetW, 1.0 / targetH);
    gl.uniform1f(pBloomLoc, (isNight ? 0.52 : (isSunset ? 0.36 : 0.24)) * qPreset.bloom);
    gl.uniform1f(pSpeedLoc, Math.min(1.0, s.vehicle.speedKmh / 300.0));
    gl.uniform1f(pMotionBlurLoc, qPreset.motionBlur);
    gl.bindVertexArray(quadVao);
    gl.drawArrays(gl.TRIANGLE_STRIP, 0, 4);
    gl.useProgram(prog);
  }

  loadWorld().then(() => requestAnimationFrame(renderFrame));
})();
