// The device's screen, playing the real firmware's frames (frames.ts, cut by tools/site_screens.py) as the story
// scrolls. The contract is ScreenPlayer in types.ts.
//
// Each scene's frames are painted, patch by patch, onto a 368 × 448 panel canvas, which is drawn at 2× onto the
// output canvas with a cross-fade, the touch indicator and the power-on ramp on top. update() draws only when one of
// those changed, so a scene at rest costs nothing and the stage uploads its texture only when it must.
import { CHAPTERS, type ScreenScene } from '#lib/story.ts';
import { atlasUrl, loadManifest, stillUrl, type Manifest, type SceneData, type Tap } from './frames.ts';
import type { ScreenPlayer, ScreenPlayerOptions } from './types.ts';

const PANEL_W = 368;
const PANEL_H = 448;
const SCALE = 2;
const OUT_W = PANEL_W * SCALE;
const OUT_H = PANEL_H * SCALE;

/** A scene that starts on a different picture from the one on screen fades into it. */
const FADE_S = 0.12;
/** With reduced motion every change is a cross-fade between resting pictures, a little slower. */
const FADE_REDUCED_S = 0.2;
/** Power-on: the panel's light comes up out of black as boot starts. */
const POWER_S = 0.5;
/** The touch indicator: a soft disc where the finger lands, on the panel's scale. */
const TOUCH_R = 28;
const TOUCH_ALPHA = 0.34;
const TOUCH_IN_S = 0.07;
const TOUCH_OUT_S = 0.23;
/** The longest step one update takes, so a tab that stalled resumes where it was instead of jumping ahead. */
const MAX_DT = 0.1;

/** Scenes in the order the story reaches them, which is the order they load in. */
const ORDER: ScreenScene[] = [...new Set(CHAPTERS.map((c) => c.screen))];

const smooth = (t: number) => t * t * (3 - 2 * t);

/** A touch indicator at a scene time: its opacity and radius (panel px), or null when it is not showing. */
function touchAt(tap: Tap, time: number): { a: number; r: number; moving: boolean } | null {
	const age = time - tap.t;
	if (age < 0) return null;
	const down = tap.held ? Infinity : Math.max(tap.hold, TOUCH_IN_S);
	if (age < down) {
		// lands a little large and settles, like a fingertip pressing in
		const k = smooth(Math.min(1, age / TOUCH_IN_S));
		return { a: TOUCH_ALPHA * k, r: TOUCH_R * (1.18 - 0.18 * k), moving: age < TOUCH_IN_S };
	}
	const k = (age - down) / TOUCH_OUT_S;
	if (k >= 1) return null;
	return { a: TOUCH_ALPHA * (1 - smooth(k)), r: TOUCH_R * (1 + 0.22 * smooth(k)), moving: true };
}

function sceneAt(chapter: number): ScreenScene {
	const i = Number.isFinite(chapter) ? Math.round(chapter) : 0;
	return CHAPTERS[Math.max(0, Math.min(CHAPTERS.length - 1, i))].screen;
}

function makeCanvas(w: number, h: number): [HTMLCanvasElement, CanvasRenderingContext2D] {
	const c = document.createElement('canvas');
	c.width = w;
	c.height = h;
	const g = c.getContext('2d', { alpha: false });
	if (!g) throw new Error('screen: no 2D canvas');
	return [c, g];
}

function loadImage(src: string): Promise<HTMLImageElement> {
	const img = new Image();
	img.decoding = 'async';
	img.src = src;
	// decode() so that the first drawImage from it does not stall a frame decoding it
	return img.decode().then(() => img);
}

export function createScreenPlayer(opts: ScreenPlayerOptions): ScreenPlayer {
	const reduced = opts.reducedMotion;
	const [canvas, g] = makeCanvas(OUT_W, OUT_H);
	/** The current scene's picture, built up frame by frame. */
	const [panel, pg] = makeCanvas(PANEL_W, PANEL_H);
	/** What was on screen when the scene changed, faded out from. */
	const [prev, prevG] = makeCanvas(OUT_W, OUT_H);
	pg.imageSmoothingEnabled = false; // patches go on 1:1, at whole pixels
	g.imageSmoothingEnabled = true;
	g.imageSmoothingQuality = 'high';
	g.fillStyle = '#000';
	g.fillRect(0, 0, OUT_W, OUT_H);

	let manifest: Manifest | null = null;
	let marks: ScreenPlayer['marks'] = {};
	/** Decoded atlases (or, with reduced motion, stills), by atlas index or scene. */
	const atlases: (HTMLImageElement | undefined)[] = [];
	const stills = new Map<ScreenScene, HTMLImageElement>();
	const loads = new Map<string, Promise<void>>();
	const asked = new Set<ScreenScene>();

	let disposed = false;
	let on = false;
	/** The scene on screen, and its data once one has started. */
	let scene: ScreenScene = ORDER[0];
	let data: SceneData | null = null;
	let time = 0;
	/** The last frame painted into the panel. */
	let frame = -1;
	/** Seconds into the cross-fade or the power-on ramp; -1 when there is none. */
	let fadeT = -1;
	let fadeLength = FADE_S;
	let powerT = -1;
	/** A touch indicator is in the picture. */
	let touchShown = false;
	/** Drawn but not yet reported by update(). The black we start with counts. */
	let dirty = true;

	/** Loads once, never rejects: a file that fails is reported once and its scene simply never plays. */
	function once(key: string, src: string, done: (img: HTMLImageElement) => void): Promise<void> {
		let p = loads.get(key);
		if (!p) {
			p = loadImage(src).then(
				(img) => {
					if (!disposed) done(img);
				},
				(err: unknown) => console.warn(`screen: could not load ${src}`, err)
			);
			loads.set(key, p);
		}
		return p;
	}

	function loadScene(s: ScreenScene): Promise<void> {
		if (!manifest) return Promise.resolve();
		if (reduced) return once(`still:${s}`, stillUrl(s), (img) => stills.set(s, img));
		const m = manifest;
		return Promise.all(
			m.scenes[s].atlases.map((i) =>
				once(`atlas:${i}`, atlasUrl(m.atlases[i]), (img) => (atlases[i] = img))
			)
		).then(() => undefined);
	}

	function playable(s: ScreenScene): boolean {
		if (!manifest) return false;
		if (reduced) return stills.has(s);
		return manifest.scenes[s].atlases.every((i) => atlases[i]);
	}

	const ready: Promise<void> = (async () => {
		try {
			manifest = await loadManifest();
			marks = Object.fromEntries(Object.entries(manifest.scenes).map(([k, v]) => [k, v.marks]));
		} catch (err) {
			console.warn('screen: could not load its frames', err);
			return;
		}
		await loadScene(ORDER[0]);
		// The rest in story order, one scene at a time. A scene the scroll reaches first is asked for directly.
		void (async () => {
			for (const s of ORDER.slice(1)) {
				if (disposed) return;
				await loadScene(s);
			}
		})();
	})();

	/** The picture on screen, when it is a scene's first or resting one; null otherwise. */
	function shownKey(): string | null {
		if (!data || fadeT >= 0 || touchShown) return null;
		if (frame === 0) return data.head;
		if (frame === data.frames.length - 1) return data.tail;
		return null;
	}

	function paint(ops: number[]): void {
		const m = manifest!;
		const c = m.cell;
		const p = m.patches;
		for (let i = 0; i < ops.length; i += 3) {
			const at = ops[i] * 5;
			const w = p[at + 3] * c;
			const h = p[at + 4] * c;
			pg.drawImage(atlases[p[at]]!, p[at + 1] * c, p[at + 2] * c, w, h, ops[i + 1] * c, ops[i + 2] * c, w, h);
		}
	}

	function start(s: ScreenScene): void {
		const next = manifest!.scenes[s];
		const fromBlack = !data;
		if (reduced || (!fromBlack && shownKey() !== next.head)) {
			prevG.drawImage(canvas, 0, 0);
			fadeT = 0;
			fadeLength = reduced ? FADE_REDUCED_S : FADE_S;
		} else {
			fadeT = -1;
		}
		if (fromBlack && !reduced) powerT = 0;
		scene = s;
		data = next;
		if (reduced) {
			// no playback: the resting picture, and the time at which the scene would have come to rest
			pg.drawImage(stills.get(s)!, 0, 0);
			frame = next.frames.length - 1;
			time = next.duration;
		} else {
			pg.fillStyle = '#000';
			pg.fillRect(0, 0, PANEL_W, PANEL_H);
			paint(next.frames[0]);
			frame = 0;
			time = 0;
		}
	}

	/** Paints the frames up to the current time; true if the picture changed. */
	function advance(): boolean {
		const d = data!;
		const target = Math.min(d.frames.length - 1, Math.floor(time * d.fps + 1e-6));
		let changed = false;
		for (; frame < target; ) {
			const ops = d.frames[++frame];
			if (ops.length) {
				paint(ops);
				changed = true;
			}
		}
		return changed;
	}

	/** Draws the touch indicators for the scene's time, at the opacity the new picture is drawn with. */
	function drawTouches(alpha: number): void {
		touchShown = false;
		if (reduced || !data) return;
		for (const tap of data.taps) {
			const t = touchAt(tap, time);
			if (!t) continue;
			touchShown = true;
			const x = tap.x * SCALE;
			const y = tap.y * SCALE;
			const r = t.r * SCALE;
			const a = t.a * alpha;
			const grad = g.createRadialGradient(x, y, 0, x, y, r);
			// a flat disc with a soft rim: reads as a fingertip, not a glow
			grad.addColorStop(0, `rgba(255,255,255,${a})`);
			grad.addColorStop(0.84, `rgba(255,255,255,${a})`);
			grad.addColorStop(1, 'rgba(255,255,255,0)');
			g.fillStyle = grad;
			g.beginPath();
			g.arc(x, y, r, 0, Math.PI * 2);
			g.fill();
		}
	}

	function draw(): void {
		let alpha = 1;
		if (fadeT >= 0) {
			g.globalAlpha = 1;
			g.drawImage(prev, 0, 0);
			alpha = smooth(Math.min(1, fadeT / fadeLength));
		}
		g.globalAlpha = alpha;
		g.drawImage(panel, 0, 0, OUT_W, OUT_H);
		drawTouches(alpha);
		g.globalAlpha = 1;
		if (powerT >= 0) {
			g.fillStyle = '#000';
			g.globalAlpha = 1 - smooth(Math.min(1, powerT / POWER_S));
			g.fillRect(0, 0, OUT_W, OUT_H);
			g.globalAlpha = 1;
		}
		if (fadeT >= fadeLength) fadeT = -1;
		if (powerT >= POWER_S) powerT = -1;
	}

	return {
		canvas,
		ready,
		powerOn() {
			on = true;
		},
		update(chapter, dt) {
			if (disposed) return false;
			dt = Math.min(Math.max(Number.isFinite(dt) ? dt : 0, 0), MAX_DT);
			let changed = dirty;
			dirty = false;
			if (!on || !manifest) return changed;

			const want = sceneAt(chapter);
			let started = false;
			if (want !== scene || !data) {
				if (playable(want)) {
					start(want);
					started = changed = true;
				} else {
					// keep the picture until it can play, and fetch its frames ahead of the background loader
					if (!asked.has(want)) {
						asked.add(want);
						void loadScene(want);
					}
				}
			}
			if (!data) return changed;

			if (!started) {
				if (fadeT >= 0) fadeT += dt;
				if (powerT >= 0) powerT += dt;
				if (!reduced) time += dt;
			}
			if (!reduced && advance()) changed = true;
			if (fadeT >= 0 || powerT >= 0) changed = true;
			if (!reduced && !changed) {
				// a touch indicator coming, going or moving, over a picture that is otherwise still
				let shown = false;
				for (const tap of data.taps) {
					const t = touchAt(tap, time);
					if (t) shown = true;
					if (t?.moving) changed = true;
				}
				if (shown !== touchShown) changed = true;
			}
			if (changed) draw();
			return changed;
		},
		get scene() {
			return scene;
		},
		get time() {
			return time;
		},
		get marks() {
			return marks;
		},
		still(s) {
			return stillUrl(s);
		},
		dispose() {
			disposed = true;
			for (const img of [...atlases, ...stills.values()]) img?.removeAttribute('src');
			atlases.length = 0;
			stills.clear();
			// zero-sized canvases hand their memory back at once (Safari counts canvas memory against a page limit)
			for (const c of [panel, prev, canvas]) c.width = c.height = 0;
		}
	};
}
