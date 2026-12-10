// 바다: 파도 변위 + 픽셀 단위 노멀, 프레넬 반사, 수심 기반 색/투명도, 해안 포말
(function () {
  const G = window.G;

  G.Water = function () {
    const T = G.terrain;
    const uniforms = {
      uTime: { value: 0 },
      uSunDir: { value: new THREE.Vector3(0, 1, 0) },
      uCamPos: { value: new THREE.Vector3() },
      uHeightTex: { value: T.heightTex },
      uTerrain: { value: new THREE.Vector2(-T.half, T.SIZE) },
      uFogColor: { value: new THREE.Color() },
      uFogDensity: { value: 0.001 },
    };
    const COMMON = /* glsl */ `
      uniform float uTime;
      uniform sampler2D uHeightTex;
      uniform vec2 uTerrain;
      float terrainH(vec2 p) {
        vec2 uv = (p - uTerrain.x) / uTerrain.y;
        return texture2D(uHeightTex, clamp(uv, 0.001, 0.999)).r * 40.0 - 30.0;
      }
      float swellH(vec2 p) {
        float h = 0.0;
        h += sin(dot(p, vec2(0.80, 0.60)) * 0.065 + uTime * 0.70) * 0.38;
        h += sin(dot(p, vec2(-0.45, 0.89)) * 0.11 + uTime * 0.95) * 0.20;
        h += sin(dot(p, vec2(0.97, -0.24)) * 0.15 + uTime * 1.20) * 0.12;
        return h;
      }
    `;
    const mat = new THREE.ShaderMaterial({
      uniforms,
      transparent: true,
      vertexShader: /* glsl */ `
        ${COMMON}
        varying vec3 vWorld;
        varying float vDepth;
        void main() {
          vec4 wp = modelMatrix * vec4(position, 1.0);
          float depth = max(-terrainH(wp.xz), 0.0);
          float atten = smoothstep(0.0, 6.0, depth);
          wp.y += swellH(wp.xz) * atten;
          vWorld = wp.xyz;
          vDepth = depth;
          gl_Position = projectionMatrix * viewMatrix * wp;
        }`,
      fragmentShader: /* glsl */ `
        ${COMMON}
        ${G.SKY_GLSL}
        uniform vec3 uCamPos;
        uniform vec3 uFogColor;
        uniform float uFogDensity;
        varying vec3 vWorld;
        varying float vDepth;

        float hash(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
        float vnoise(vec2 p) {
          vec2 i = floor(p), f = fract(p); f = f * f * (3.0 - 2.0 * f);
          return mix(mix(hash(i), hash(i + vec2(1, 0)), f.x), mix(hash(i + vec2(0, 1)), hash(i + vec2(1, 1)), f.x), f.y);
        }
        vec2 g;
        void W(vec2 p, vec2 d, float f, float a, float s) {
          d = normalize(d);
          g += d * f * a * cos(dot(p, d) * f + uTime * s);
        }
        vec3 waveNormal(vec2 p, float dist) {
          g = vec2(0.0);
          float fine = exp(-dist * 0.004);
          float vfine = exp(-dist * 0.02);
          W(p, vec2(0.80, 0.60), 0.065, 0.38, 0.70);
          W(p, vec2(-0.45, 0.89), 0.11, 0.20, 0.95);
          W(p, vec2(0.97, -0.24), 0.15, 0.12, 1.20);
          W(p, vec2(0.30, 0.95), 0.42, 0.05 * fine, 1.9);
          W(p, vec2(-0.90, 0.20), 0.61, 0.035 * fine, 2.3);
          W(p, vec2(0.65, -0.70), 0.93, 0.025 * fine, 2.9);
          W(p, vec2(-0.20, -0.98), 1.37, 0.016 * fine, 3.4);
          W(p, vec2(0.99, 0.10), 2.10, 0.010 * vfine, 4.1);
          W(p, vec2(-0.6, 0.8), 3.30, 0.007 * vfine, 5.3);
          W(p, vec2(0.4, -0.9), 4.70, 0.005 * vfine, 6.2);
          return normalize(vec3(-g.x, 1.0, -g.y));
        }

        void main() {
          vec3 toCam = uCamPos - vWorld;
          float dist = length(toCam);
          vec3 V = toCam / dist;
          vec3 N = waveNormal(vWorld.xz, dist);
          float depth = max(vWorld.y - terrainH(vWorld.xz), 0.0);

          float day = smoothstep(-0.18, 0.25, uSunDir.y);
          float light = 0.03 + 0.97 * day;
          float cosT = max(dot(N, V), 0.0);
          float fres = 0.02 + 0.98 * pow(1.0 - cosT, 5.0);
          vec3 R = reflect(-V, N); R.y = abs(R.y);
          vec3 sky = skyColor(R);

          vec3 deep = vec3(0.004, 0.035, 0.06);
          vec3 shallow = vec3(0.05, 0.38, 0.36);
          vec3 water = mix(shallow, deep, 1.0 - exp(-depth * 0.16)) * light;
          // 파고 꼭대기의 산란광
          float sss = pow(max(dot(V, -uSunDir + N * 0.4), 0.0), 3.0) * 0.12 * day;
          water += vec3(0.05, 0.25, 0.2) * sss;

          vec3 col = mix(water, sky, fres);
          float spec = pow(max(dot(R, uSunDir), 0.0), 700.0) * 14.0 * smoothstep(-0.02, 0.1, uSunDir.y);
          col += vec3(1.0, 0.9, 0.75) * spec;

          // 해안 포말
          float n = vnoise(vWorld.xz * 0.6 + uTime * 0.15) * 0.6 + vnoise(vWorld.xz * 2.3 - uTime * 0.2) * 0.4;
          float shore = smoothstep(0.9, 0.0, depth + n * 0.35);
          float bands = smoothstep(0.55, 1.0, sin(depth * 4.0 - uTime * 1.3 + n * 2.5)) * smoothstep(2.8, 0.4, depth);
          float foam = clamp((shore + bands * 0.7) * smoothstep(0.25, 0.75, n + 0.2), 0.0, 1.0);
          col = mix(col, vec3(0.85, 0.88, 0.86) * light, foam * 0.85);

          float alpha = mix(0.25, 1.0, 1.0 - exp(-depth * 0.55));
          alpha = clamp(max(alpha + fres * 0.4, foam), 0.0, 1.0);
          alpha *= smoothstep(0.0, 0.08, depth);

          float fogF = 1.0 - exp(-uFogDensity * uFogDensity * dist * dist);
          col = mix(col, uFogColor, fogF);
          alpha = mix(alpha, 1.0, fogF);
          gl_FragColor = vec4(col, alpha);
          #include <tonemapping_fragment>
          #include <colorspace_fragment>
        }`,
    });
    const geo = new THREE.PlaneGeometry(6000, 6000, 300, 300);
    geo.rotateX(-Math.PI / 2);
    const mesh = new THREE.Mesh(geo, mat);
    mesh.frustumCulled = false;
    mesh.renderOrder = 1;

    return {
      mesh, uniforms,
      update(camera, t) {
        uniforms.uTime.value = t;
        uniforms.uCamPos.value.copy(camera.position);
        // 격자 단위로 카메라를 따라가 끝이 보이지 않게
        mesh.position.set(Math.round(camera.position.x / 20) * 20, 0, Math.round(camera.position.z / 20) * 20);
      },
    };
  };

  // JS 측 파고 (수영 시 카메라 출렁임용)
  G.waveHeightAt = function (x, z, t) {
    return Math.sin((x * 0.8 + z * 0.6) * 0.065 + t * 0.7) * 0.38 +
      Math.sin((x * -0.45 + z * 0.89) * 0.11 + t * 0.95) * 0.2 +
      Math.sin((x * 0.97 - z * 0.24) * 0.15 + t * 1.2) * 0.12;
  };
})();
