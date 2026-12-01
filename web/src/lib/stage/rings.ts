// Bluetooth: thin emerald rings going out from the device, expanding and fading, on a loop. One quad and a shader,
// so the lines stay a constant hairline at any size and need no geometry per ring.
import { Color, DoubleSide, Mesh, PlaneGeometry, ShaderMaterial } from 'three';

/** The device's own emerald (main/ui/ui.cpp, --device-mint). */
const MINT = '#3ddc97';
const SIZE = 300; // mm: the quad; the rings fade out before its edge

export interface Rings {
	mesh: Mesh;
	/** `strength` 0..1 fades the whole effect; `time` in seconds drives the loop; `still` freezes it (reduced motion). */
	update(time: number, strength: number, still: boolean): void;
}

export function buildRings(): Rings {
	const material = new ShaderMaterial({
		uniforms: {
			uTime: { value: 0 },
			uStrength: { value: 0 },
			uStill: { value: 0 },
			uColor: { value: new Color(MINT) },
			uR0: { value: 27 },
			uR1: { value: 120 }
		},
		vertexShader: /* glsl */ `
			varying vec2 vPos;
			void main() {
				vPos = position.xy;
				gl_Position = projectionMatrix * modelViewMatrix * vec4(position, 1.0);
			}
		`,
		fragmentShader: /* glsl */ `
			uniform float uTime;
			uniform float uStrength;
			uniform float uStill;
			uniform vec3 uColor;
			uniform float uR0;
			uniform float uR1;
			varying vec2 vPos;
			const float PERIOD = 2.8;
			void main() {
				float d = length(vPos);
				float px = fwidth(d);
				float a = 0.0;
				for (int k = 0; k < 3; k++) {
					float p = fract(uTime / PERIOD + float(k) / 3.0);
					p = mix(p, (float(k) + 0.6) / 3.4, uStill);
					// Fast out of the device, slowing as it spreads.
					float r = mix(uR0, uR1, 1.0 - (1.0 - p) * (1.0 - p));
					float halfWidth = px * mix(0.55, 0.3, p);
					float line = 1.0 - smoothstep(halfWidth, halfWidth + px, abs(d - r));
					float fade = 0.85 * smoothstep(0.0, 0.1, p) * pow(1.0 - p, 1.5);
					a += line * fade;
				}
				gl_FragColor = vec4(uColor, min(a, 1.0) * uStrength);
				#include <colorspace_fragment>
			}
		`,
		transparent: true,
		depthWrite: false,
		side: DoubleSide,
		toneMapped: false
	});
	const mesh = new Mesh(new PlaneGeometry(SIZE, SIZE), material);
	mesh.name = 'bluetooth-rings';
	mesh.renderOrder = 20;
	return {
		mesh,
		update(time, strength, still) {
			material.uniforms.uTime.value = time;
			material.uniforms.uStrength.value = strength;
			material.uniforms.uStill.value = still ? 1 : 0;
			mesh.visible = strength > 0.002;
		}
	};
}
