(() => {
  'use strict';

  function computeNormals(verts, tris) {
    const n = new Float32Array(verts.length);
    for (let i = 0; i < tris.length; i += 3) {
      const i0 = tris[i] * 3, i1 = tris[i + 1] * 3, i2 = tris[i + 2] * 3;
      const ux = verts[i1] - verts[i0], uy = verts[i1 + 1] - verts[i0 + 1], uz = verts[i1 + 2] - verts[i0 + 2];
      const vx = verts[i2] - verts[i0], vy = verts[i2 + 1] - verts[i0 + 1], vz = verts[i2 + 2] - verts[i0 + 2];
      const nx = uy * vz - uz * vy, ny = uz * vx - ux * vz, nz = ux * vy - uy * vx;
      n[i0] += nx; n[i0 + 1] += ny; n[i0 + 2] += nz;
      n[i1] += nx; n[i1 + 1] += ny; n[i1 + 2] += nz;
      n[i2] += nx; n[i2 + 1] += ny; n[i2 + 2] += nz;
    }
    const out = new Array(n.length);
    for (let i = 0; i < n.length; i += 3) {
      const len = Math.hypot(n[i], n[i + 1], n[i + 2]) || 1;
      out[i] = n[i] / len; out[i + 1] = n[i + 1] / len; out[i + 2] = n[i + 2] / len;
    }
    return out;
  }

  function readAccessor(gltf, binView, accIdx) {
    const acc = gltf.accessors[accIdx];
    const bv = gltf.bufferViews[acc.bufferView];
    const compCount = acc.type === 'SCALAR' ? 1 : (acc.type === 'VEC2' ? 2 : (acc.type === 'VEC3' ? 3 : 4));
    const byteOff = (bv.byteOffset || 0) + (acc.byteOffset || 0);
    const stride = bv.byteStride || 0;
    const ct = acc.componentType;
    const elemBytes = (ct === 5126 || ct === 5125) ? 4 : (ct === 5123 || ct === 5122 ? 2 : 1);
    const step = stride > 0 ? stride : compCount * elemBytes;
    const out = ct === 5126 ? new Float32Array(acc.count * compCount) : new Uint32Array(acc.count * compCount);
    for (let i = 0; i < acc.count; i++) {
      const base = byteOff + i * step;
      for (let c = 0; c < compCount; c++) {
        const off = base + c * elemBytes;
        if (ct === 5126) out[i * compCount + c] = binView.getFloat32(off, true);
        else if (ct === 5125) out[i * compCount + c] = binView.getUint32(off, true);
        else if (ct === 5123) out[i * compCount + c] = binView.getUint16(off, true);
        else if (ct === 5121) out[i * compCount + c] = binView.getUint8(off);
      }
    }
    return out;
  }

  // Parses any Blender-exported glTF 2.0 binary (.glb) and fits it to the vehicle chassis frame (+X forward, +Z up)
  window.ApexGlbImporter = {
    parseGlbCar(arrayBuffer, targetMeta) {
      const dv = new DataView(arrayBuffer);
      if (dv.byteLength < 20 || dv.getUint32(0, true) !== 0x46546C67) {
        throw new Error('Invalid .glb binary header (must be glTF 2.0 .glb from Blender)');
      }
      const len = dv.getUint32(8, true);
      let off = 12, gltf = null, binStart = 0, binLen = 0;
      while (off + 8 <= len) {
        const chunkLen = dv.getUint32(off, true);
        const chunkType = dv.getUint32(off + 4, true);
        if (chunkType === 0x4E4F534A) {
          const text = new TextDecoder('utf-8').decode(new Uint8Array(arrayBuffer, off + 8, chunkLen));
          gltf = JSON.parse(text);
        } else if (chunkType === 0x004E4942) {
          binStart = off + 8; binLen = chunkLen;
        }
        off += 8 + chunkLen;
      }
      if (!gltf || !gltf.meshes || !binStart) throw new Error('Missing JSON or BIN chunk inside .glb');
      const binView = new DataView(arrayBuffer, binStart, binLen);

      const rawParts = [];
      let minX = 1e9, maxX = -1e9, minY = 1e9, maxY = -1e9, minZ = 1e9, maxZ = -1e9;

      for (const mesh of gltf.meshes) {
        const mName = (mesh.name || '').toLowerCase();
        for (const prim of (mesh.primitives || [])) {
          if (prim.attributes.POSITION === undefined) continue;
          const pos = readAccessor(gltf, binView, prim.attributes.POSITION);
          const nrm = prim.attributes.NORMAL !== undefined ? readAccessor(gltf, binView, prim.attributes.NORMAL) : null;
          let tris;
          if (prim.indices !== undefined) {
            tris = Array.from(readAccessor(gltf, binView, prim.indices));
          } else {
            tris = Array.from({ length: pos.length / 3 }, (_, i) => i);
          }
          // glTF (+Y up, +Z or -Z forward) -> UE (+X forward, +Z up)
          const verts = new Array(pos.length);
          const norms = nrm ? new Array(nrm.length) : null;
          for (let i = 0; i < pos.length; i += 3) {
            const gx = pos[i], gy = pos[i + 1], gz = pos[i + 2];
            const ux = gz, uy = gx, uz = gy;
            verts[i] = ux; verts[i + 1] = uy; verts[i + 2] = uz;
            if (ux < minX) minX = ux; if (ux > maxX) maxX = ux;
            if (uy < minY) minY = uy; if (uy > maxY) maxY = uy;
            if (uz < minZ) minZ = uz; if (uz > maxZ) maxZ = uz;
            if (norms) {
              norms[i] = nrm[i + 2]; norms[i + 1] = nrm[i]; norms[i + 2] = nrm[i + 1];
            }
          }
          const mat = prim.material !== undefined && gltf.materials ? gltf.materials[prim.material] : null;
          const matName = (mat && mat.name ? mat.name : mName).toLowerCase();
          let section = 0;
          if (matName.includes('glass') || matName.includes('window')) section = 1;
          else if (matName.includes('tire') || matName.includes('trim') || matName.includes('carbon') || matName.includes('grille')) section = 5;
          else if (matName.includes('head')) section = 8;
          else if (matName.includes('tail') || matName.includes('brake')) section = 9;
          else if (matName.includes('chrome') || matName.includes('exhaust')) section = 7;
          rawParts.push({ section, verts, norms: norms || computeNormals(verts, tris), tris });
        }
      }

      if (!rawParts.length) throw new Error('No 3D triangles found in .glb');
      const spanX = Math.max(0.01, maxX - minX);
      const spanY = Math.max(0.01, maxY - minY);
      const cx = (minX + maxX) * 0.5, cy = (minY + maxY) * 0.5;
      const targetLen = (targetMeta && targetMeta.wheelbase) ? targetMeta.wheelbase * 1.72 : 4.65;
      const scale = spanX >= spanY ? (targetLen / spanX) : (targetLen / spanY);

      const chassisSections = rawParts.map(p => {
        const sv = new Array(p.verts.length);
        for (let i = 0; i < p.verts.length; i += 3) {
          sv[i] = (p.verts[i] - cx) * scale;
          sv[i + 1] = (p.verts[i + 1] - cy) * scale;
          sv[i + 2] = (p.verts[i + 2] - minZ) * scale + 0.04;
        }
        return { section: p.section, verts: sv, norms: p.norms, tris: p.tris };
      });
      return chassisSections;
    }
  };
})();
