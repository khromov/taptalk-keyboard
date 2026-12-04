<!--
	On-device noise reduction: a recording drawn as a recorder's mirrored bars, and a scan line ("DSP") sweeping across
	it. Ahead of the line the recording carries the hum, the hiss and the chatter of the room: ragged bars, fuzz between
	them, a floor of noise filling even the pauses. Behind it only the voice is left, and the pauses are silent. The
	signal is synthetic and seeded, so the picture is the same on every visit, and a narrow screen shows the start of
	the same recording a wide one does.

	The firmware does not do this yet (it applies a fixed microphone gain and nothing else), so the section says it is
	coming; SHIPPED switches it over once it is there.

	The canvas animates only while it is on screen and the tab is visible. With reduced motion asked for it is a still:
	the line halfway, clean to its left and noisy to its right. Without scripts the same still is inline SVG, rendered
	at build time from the same signal.
-->
<script lang="ts" module>
	/**
	 * Whether the firmware does this yet. true removes the "Coming soon" tag and puts the copy in the present tense.
	 */
	const SHIPPED = false;

	const BODY = SHIPPED
		? 'Noise reduction is built into the device itself. It clears out hum and background chatter before your words go anywhere.'
		: 'Noise reduction is being built into the device itself. It will clear out hum and background chatter before your words go anywhere.';

	type Signal = {
		/** The voice alone, 0..1 per bar: what the cleanup leaves */
		speech: Float32Array;
		/** The steady part of the noise: mains hum and far-off voices */
		floor: Float32Array;
		/** Broadband hiss: how deep it reaches at each bar, and how fast and from where it shimmers */
		hiss: Float32Array;
		rate: Float32Array;
		phase: Float32Array;
	};

	/** mulberry32: small and seeded, so the recording is the same in the build and in every browser */
	function rng(seed: number): () => number {
		return () => {
			seed = (seed + 0x6d2b79f5) | 0;
			let t = Math.imul(seed ^ (seed >>> 15), 1 | seed);
			t = (t + Math.imul(t ^ (t >>> 7), 61 | t)) ^ t;
			return ((t ^ (t >>> 14)) >>> 0) / 4294967296;
		};
	}

	/**
	 * A recording `count` bars long. Every stream is drawn in bar order and cut off at the end, never stretched, so a
	 * shorter recording is the start of a longer one.
	 */
	function makeSignal(count: number): Signal {
		const speech = new Float32Array(count);
		const floor = new Float32Array(count);
		const hiss = new Float32Array(count);
		const rate = new Float32Array(count);
		const phase = new Float32Array(count);

		// Speech: phrases of a few words, words of one to four syllables, each syllable a swell a few bars long
		const words = rng(0x5eed);
		let i = 5; // a moment of silence first
		while (i < count) {
			const inPhrase = 2 + Math.floor(words() * 4);
			for (let w = 0; w < inPhrase && i < count; w++) {
				const syllables = 1 + Math.floor(words() ** 1.6 * 4);
				const loud = 0.55 + words() * 0.45;
				for (let s = 0; s < syllables; s++) {
					const len = 3 + Math.floor(words() * 5);
					const peak = loud * (0.7 + words() * 0.3);
					for (let k = 0; k < len && i + k < count; k++) {
						const swell = Math.sin((Math.PI * (k + 0.5)) / len) ** 0.7;
						speech[i + k] = Math.max(speech[i + k], peak * swell);
					}
					// The next syllable starts on this one's last bar: a dip between them, not a gap
					i += len - 1;
				}
				i += 2 + Math.floor(words() * 3);
			}
			i += 6 + Math.floor(words() * 8);
		}

		// Chatter: other voices across the room, low swells that take no notice of the speech
		const room = rng(0xc4a7);
		for (let c = Math.floor(room() * 6); c < count; ) {
			const len = 4 + Math.floor(room() * 7);
			const peak = 0.08 + room() * 0.18;
			for (let k = 0; k < len && c + k < count; k++) {
				floor[c + k] = Math.max(floor[c + k], peak * Math.sin((Math.PI * (k + 0.5)) / len));
			}
			c += len + Math.floor(room() * 9);
		}

		const grain = rng(0xb0b);
		for (let j = 0; j < count; j++) {
			// The grain of a voice: no two neighbouring bars quite alike
			const g = grain();
			if (speech[j] > 0) speech[j] *= 0.7 + g * 0.3;
			// Hum under everything: steady, slowly beating
			floor[j] = Math.hypot(floor[j], 0.085 + 0.03 * Math.sin(j * 0.21));
			hiss[j] = 0.03 + grain() ** 2 * 0.2;
			rate[j] = 1.4 + grain() * 3.4;
			phase[j] = grain() * Math.PI * 2;
		}
		return { speech, floor, hiss, rate, phase };
	}

	/** Bar j's level as recorded, at time t (s): the voice and the steady noise add as power, the hiss shimmers on top */
	function noisyAt(sig: Signal, j: number, t: number): number {
		const s = sig.speech[j];
		const f = sig.floor[j];
		const shimmer = 0.55 + 0.45 * Math.sin(t * sig.rate[j] + sig.phase[j]);
		return Math.min(1, Math.sqrt(s * s + f * f) + sig.hiss[j] * shimmer);
	}

	/** The fuzz in the gap after bar j: hiss, the room, and a little of the voice smeared into it */
	function fuzzAt(sig: Signal, j: number, t: number): number {
		const shimmer = 0.5 + 0.5 * Math.sin(t * sig.rate[j] * 1.37 + sig.phase[j] * 1.9);
		return Math.min(1, 0.45 * sig.speech[j] + 0.8 * sig.floor[j] + 1.2 * sig.hiss[j] * shimmer);
	}

	// Canvas geometry, in css px: the DSP tag on top, the wave under it. The still SVG's CSS repeats these.
	const TAG_H = 16;
	const WAVE_TOP = 30;
	const WAVE_BOTTOM = 4;
	/** The tallest bar fills this much of the wave's height */
	const HEADROOM = 0.94;

	type Rgb = readonly [number, number, number];
	const PAPER: Rgb = [243, 243, 239]; // --paper
	const INK: Rgb = [13, 13, 12]; // --ink
	const MINT: Rgb = [61, 220, 151]; // --device-mint
	/** The noisy bars: --ink-3 at 60 % on the paper, solid so it can be mixed */
	const HAZE: Rgb = [161, 161, 156];
	// Comma syntax: older canvases do not read the space-separated kind
	const rgb = (a: Rgb, b: Rgb, k: number) =>
		`rgb(${a.map((v, i) => Math.round(v + (b[i] - v) * k)).join(', ')})`;
	const NOISY = rgb(HAZE, HAZE, 0);
	const FUZZ = rgb(HAZE, PAPER, 0.4);
	const CLEAN = rgb(INK, INK, 0);
	const EMERALD = rgb(MINT, MINT, 0);
	/** Colour steps, made once so a frame never builds a string: the bars just behind the line, emerald cooling into
	 *  ink; and every bar, ink into haze, as the noise comes back for the next pass */
	const STEPS = 24;
	const TRAIL = Array.from({ length: STEPS }, (_, k) => rgb(MINT, INK, (k / (STEPS - 1)) ** 0.8));
	const RETURN = Array.from({ length: STEPS }, (_, k) => rgb(INK, HAZE, k / (STEPS - 1)));

	/**
	 * The still for pages without scripts: `count` bars 4 units apart in a box 1000 units high (the wave's box, not
	 * the tag's), the left half clean and the right half noisy. One path per colour.
	 */
	function still(count: number) {
		const sig = makeSignal(count);
		let clean = '';
		let noisy = '';
		let fuzz = '';
		// A zero-length line with round caps is a dot: the silence
		const stroke = (x: number, a: number) => {
			const reach = Math.max(0.5, Math.round(a * HEADROOM * 500));
			return `M${x} ${500 - reach}v${reach * 2}`;
		};
		for (let j = 0; j < count; j++) {
			if (j < count / 2) {
				clean += stroke(j * 4 + 2, sig.speech[j]);
			} else {
				noisy += stroke(j * 4 + 2, noisyAt(sig, j, 0));
				fuzz += stroke(j * 4 + 4, fuzzAt(sig, j, 0));
			}
		}
		return { count, clean, noisy, fuzz };
	}
	const STILLS = [
		{ ...still(300), which: 'wide' },
		{ ...still(100), which: 'narrow' }
	];
</script>

<script lang="ts">
	import { onMount } from 'svelte';

	let canvas: HTMLCanvasElement;
	/** The canvas is drawing: until then (and without scripts) the still SVG shows instead */
	let live = $state(false);
	/** Each label is lit while its side of the line has something to show */
	let cleanLit = $state(true);
	let noisyLit = $state(true);

	onMount(() => {
		const ctx = canvas.getContext('2d');
		// No 2D canvas: the still stays
		if (!ctx) return;
		live = true;

		const motion = matchMedia('(prefers-reduced-motion: reduce)');
		let reduced = motion.matches;

		// One pass, in seconds: the line fades in at the left edge, sweeps across, rests at the right edge while it
		// fades, then the noise comes back over the whole recording for the next pass
		const FADE_IN = 0.35;
		const REST = 0.9;
		const COME_BACK = 0.8;
		/** The glow around the line: a long wake behind it, a short lead ahead (css px) */
		const WAKE = 56;
		const LEAD = 14;
		const TAG_FONT = '500 9px "Geist Mono Variable", ui-monospace, monospace';

		// Layout, redone only on a resize
		let w = 0;
		let h = 0;
		let dpr = 1;
		let n = 0;
		let barWidth = 2;
		let hairWidth = 1;
		/** From a bar's centre to the middle of the gap after it */
		let gap = 2;
		let mid = 0;
		let half = 0;
		let settle = 12;
		let trail = 120;
		let sweep = 4;
		let sig = makeSignal(0);
		let xs = new Float32Array(0);
		let tagW = 0;
		const glow = document.createElement('canvas');

		// Animation
		let time = 0;
		let last = 0;
		let raf = 0;
		let onScreen = false;

		function layout(width: number, height: number) {
			w = width;
			h = height;
			dpr = Math.min(3, devicePixelRatio || 1);
			canvas.width = Math.round(w * dpr);
			canvas.height = Math.round(h * dpr);

			// Phones get finer bars, so a few words still fit
			const pitch = w < 560 ? 3 : 4;
			n = Math.max(0, Math.floor(w / pitch));
			if (sig.speech.length !== n) sig = makeSignal(n);
			xs = new Float32Array(n);
			// Each bar a whole number of device pixels wide, starting on a device pixel, so its edges stay sharp
			const barPx = Math.max(1, Math.round((pitch / 2) * dpr));
			const offset = (w - n * pitch) / 2;
			for (let j = 0; j < n; j++) {
				const left = Math.round((offset + j * pitch + pitch / 4) * dpr);
				xs[j] = (left + barPx / 2) / dpr;
			}
			barWidth = barPx / dpr;
			hairWidth = Math.max(1, Math.round(dpr * 0.5)) / dpr;
			gap = Math.round((pitch / 2) * dpr) / dpr;
			mid = (WAVE_TOP + h - WAVE_BOTTOM) / 2;
			half = ((h - WAVE_BOTTOM - WAVE_TOP) / 2) * HEADROOM;
			settle = pitch * 3;
			trail = Math.min(150, w * 0.14);
			// About 300 px a second, but never hurried on a phone or slow on a wide screen
			sweep = Math.min(5, Math.max(3.2, w / 300));

			// The glow, drawn once per size and stamped each frame: a soft emerald band, longer behind the line than
			// ahead of it, fading out under the tag
			glow.width = Math.round((WAKE + LEAD) * dpr);
			glow.height = canvas.height;
			const g = glow.getContext('2d');
			if (g) {
				const across = g.createLinearGradient(0, 0, glow.width, 0);
				const at = WAKE / (WAKE + LEAD);
				across.addColorStop(0, 'rgba(61, 220, 151, 0)');
				across.addColorStop(at * 0.55, 'rgba(61, 220, 151, 0.1)');
				across.addColorStop(at, 'rgba(61, 220, 151, 0.34)');
				across.addColorStop(1, 'rgba(61, 220, 151, 0)');
				g.fillStyle = across;
				g.fillRect(0, 0, glow.width, glow.height);
				g.globalCompositeOperation = 'destination-in';
				// Brightest across the middle of the wave, so the band has no hard top or bottom edge
				const down = g.createLinearGradient(0, 0, 0, glow.height);
				down.addColorStop(0, 'rgba(0, 0, 0, 0)');
				down.addColorStop(Math.min(0.3, (WAVE_TOP * dpr) / glow.height), 'rgba(0, 0, 0, 0.55)');
				down.addColorStop(0.4, 'rgba(0, 0, 0, 1)');
				down.addColorStop(0.65, 'rgba(0, 0, 0, 1)');
				down.addColorStop(1, 'rgba(0, 0, 0, 0.15)');
				g.fillStyle = down;
				g.fillRect(0, 0, glow.width, glow.height);
			}

			// Resizing the canvas reset its state
			ctx!.setTransform(dpr, 0, 0, dpr, 0, 0);
			ctx!.lineCap = 'round';
			measureTag();
		}

		function measureTag() {
			ctx!.font = TAG_FONT;
			ctx!.textAlign = 'center';
			ctx!.textBaseline = 'middle';
			tagW = Math.ceil(ctx!.measureText('DSP').width) + 12;
		}

		/** One bar on the current path: a round-capped stroke with its caps inside its height; at zero, a dot */
		function bar(x: number, a: number, width: number) {
			const reach = Math.max(0.25, a * half - width / 2);
			ctx!.moveTo(x, mid - reach);
			ctx!.lineTo(x, mid + reach);
		}

		const smooth = (k: number) => k * k * (3 - 2 * k);

		/**
		 * One picture. scan: the line's x (css px); alpha: the line's opacity; back: how far the noise has come back
		 * (0..1) over the bars the line has passed; t: the hiss's clock (s).
		 */
		function draw(scan: number, alpha: number, back: number, t: number) {
			const c = ctx!;
			c.clearRect(0, 0, w, h);
			if (alpha > 0) {
				c.globalAlpha = alpha;
				c.drawImage(glow, scan - WAKE, 0, WAKE + LEAD, h);
				c.globalAlpha = 1;
			}

			// The fuzz in the gaps: ahead of the line, and behind it only as the noise comes back
			c.lineWidth = hairWidth;
			c.strokeStyle = FUZZ;
			c.beginPath();
			for (let j = 0; j < n; j++) if (xs[j] + gap >= scan) bar(xs[j] + gap, fuzzAt(sig, j, t), hairWidth);
			c.stroke();
			if (back > 0) {
				c.globalAlpha = back;
				c.beginPath();
				for (let j = 0; j < n; j++) if (xs[j] + gap < scan) bar(xs[j] + gap, fuzzAt(sig, j, t), hairWidth);
				c.stroke();
				c.globalAlpha = 1;
			}

			// The bars ahead of the line: as recorded
			c.lineWidth = barWidth;
			c.strokeStyle = NOISY;
			c.beginPath();
			for (let j = 0; j < n; j++) if (xs[j] >= scan) bar(xs[j], noisyAt(sig, j, t), barWidth);
			c.stroke();

			// Behind it, past the trail: the voice alone (or, as the noise comes back, part way to noisy again)
			const reach = trail * alpha;
			c.strokeStyle = back > 0 ? RETURN[Math.round(back * (STEPS - 1))] : CLEAN;
			c.beginPath();
			for (let j = 0; j < n; j++) {
				const d = scan - xs[j];
				if (d <= 0 || (back === 0 && d < reach)) continue;
				const clean = sig.speech[j];
				bar(xs[j], back > 0 ? clean + (noisyAt(sig, j, t) - clean) * back : clean, barWidth);
			}
			c.stroke();

			// The trail: just behind the line the bars settle from noisy to clean, and cool from emerald to ink
			if (back === 0) {
				for (let j = 0; j < n; j++) {
					const d = scan - xs[j];
					if (d <= 0 || d >= reach) continue;
					const noisy = noisyAt(sig, j, t);
					const k = d < settle ? smooth(d / settle) : 1;
					c.strokeStyle = TRAIL[Math.min(STEPS - 1, Math.floor((d / reach) * STEPS))];
					c.beginPath();
					bar(xs[j], noisy + (sig.speech[j] - noisy) * k, barWidth);
					c.stroke();
				}
			}

			if (alpha > 0) {
				c.globalAlpha = alpha;
				// The line, from under the tag to the bottom, on whole device pixels
				const x = Math.round(scan * dpr) / dpr;
				c.fillStyle = EMERALD;
				c.fillRect(x - 1, TAG_H, 2, h - TAG_H);
				// The tag, kept inside the canvas at either edge
				const left = Math.min(w - tagW, Math.max(0, x - tagW / 2));
				c.beginPath();
				if (c.roundRect) c.roundRect(left, 0, tagW, TAG_H, TAG_H / 2);
				else c.rect(left, 0, tagW, TAG_H);
				c.fill();
				c.fillStyle = CLEAN;
				c.fillText('DSP', left + tagW / 2, TAG_H / 2 + 0.5);
				c.globalAlpha = 1;
			}
		}

		function paint() {
			if (!w || !h) return;
			if (reduced) {
				draw(w / 2, 1, 0, 0);
				cleanLit = noisyLit = true;
				return;
			}
			const p = time % (FADE_IN + sweep + REST + COME_BACK);
			let scan = w;
			let alpha = 1;
			let back = 0;
			if (p < FADE_IN) {
				scan = 0;
				alpha = p / FADE_IN;
			} else if (p < FADE_IN + sweep) {
				scan = ((p - FADE_IN) / sweep) * w;
			} else if (p < FADE_IN + sweep + REST) {
				alpha = 1 - Math.min(1, (p - FADE_IN - sweep) / (REST * 0.6));
			} else {
				alpha = 0;
				back = smooth((p - FADE_IN - sweep - REST) / COME_BACK);
			}
			draw(scan, alpha, back, time);
			cleanLit = scan > w * 0.12 && back < 0.5;
			noisyLit = scan < w * 0.88 || back >= 0.5;
		}

		function frame(now: number) {
			raf = requestAnimationFrame(frame);
			// A stall is not time for the sweep to jump over (and a pause off screen never counts: run() restarts the clock)
			if (last) time += Math.min(0.25, (now - last) / 1000);
			last = now;
			paint();
		}

		/** Animate only while it can be seen and motion is welcome */
		function run() {
			const go = onScreen && !reduced && !document.hidden;
			if (go && !raf) {
				last = 0;
				raf = requestAnimationFrame(frame);
			} else if (!go && raf) {
				cancelAnimationFrame(raf);
				raf = 0;
			}
		}

		const ro = new ResizeObserver((entries) => {
			const box = entries[entries.length - 1].contentRect;
			layout(box.width, box.height);
			paint();
		});
		// The device-pixel box also reports a change of pixel ratio (a window dragged to another screen); not every
		// browser has it
		try {
			ro.observe(canvas, { box: 'device-pixel-content-box' });
		} catch {
			ro.observe(canvas);
		}

		const io = new IntersectionObserver(
			(entries) => {
				onScreen = entries[entries.length - 1].isIntersecting;
				run();
			},
			{ rootMargin: '60px 0px' }
		);
		io.observe(canvas);

		const onVisibility = () => run();
		document.addEventListener('visibilitychange', onVisibility);
		const onMotion = (e: MediaQueryListEvent) => {
			reduced = e.matches;
			run();
			paint();
		};
		motion.addEventListener('change', onMotion);

		// The tag's face may arrive after the first picture: measure it again then
		document.fonts?.load(TAG_FONT).then(() => {
			if (!w) return;
			measureTag();
			paint();
		});

		return () => {
			ro.disconnect();
			io.disconnect();
			document.removeEventListener('visibilitychange', onVisibility);
			motion.removeEventListener('change', onMotion);
			cancelAnimationFrame(raf);
			raf = 0;
			w = 0;
		};
	});
</script>

<section id="noise" class="noise" aria-labelledby="noise-title">
	<header class="words">
		<div>
			{#if !SHIPPED}
				<p class="soon mono">Coming soon</p>
			{/if}
			<h3 id="noise-title" class="display">Just your <em>voice.</em></h3>
		</div>
		<p class="body">{BODY}</p>
	</header>

	<!-- A picture of what the words say, so a screen reader skips it -->
	<div class="scope" aria-hidden="true">
		<div class="screen">
			<canvas bind:this={canvas}></canvas>
			{#if !live}
				<div class="still">
					{#each STILLS as s (s.which)}
						<svg class={s.which} viewBox="0 0 {s.count * 4} 1000" preserveAspectRatio="none">
							<path class="hair" d={s.fuzz} stroke={FUZZ} />
							<path d={s.noisy} stroke={NOISY} />
							<path d={s.clean} stroke={CLEAN} />
						</svg>
					{/each}
					<span class="line"></span>
					<span class="tag mono">DSP</span>
				</div>
			{/if}
		</div>
		<div class="legend mono">
			<span class:dim={!cleanLit}>Clean</span>
			<span class:dim={!noisyLit}>Noisy</span>
		</div>
	</div>
</section>

<style>
	.noise {
		padding-top: clamp(28px, 5vh, 48px);
		border-top: 1px solid var(--ink);
	}

	/* Phones: the headline over its line. Wider: side by side on the callouts' 7:5 split. */
	.words {
		display: grid;
		gap: 14px;
	}
	.soon {
		display: inline-flex;
		align-items: center;
		height: 24px;
		margin-bottom: 18px;
		padding: 0 10px;
		border: 1px solid var(--device-mint);
		border-radius: 999px;
		color: var(--accent-ink);
		line-height: 1;
	}
	h3 {
		font-size: calc(var(--display-scale-small) * clamp(2rem, 4.4vw, 3.5rem));
		line-height: 0.95;
		text-wrap: balance;
		/* The display face's tight leading clips descenders without a little room */
		padding-bottom: 0.04em;
	}
	/* The second half in the display face's accent (the serif's italic), like the story's headlines */
	h3 em {
		font-style: var(--display-accent);
	}
	.body {
		max-width: 26rem;
		color: var(--ink-2);
		text-wrap: pretty;
	}

	.scope {
		margin-top: clamp(40px, 7vh, 72px);
	}
	.screen {
		position: relative;
		height: clamp(160px, 18vw, 260px);
	}
	canvas {
		position: absolute;
		inset: 0;
		width: 100%;
		height: 100%;
	}

	/* The still, laid out like the canvas: the tag (16px) on top, the wave from 30px down to 4px from the bottom */
	.still svg {
		position: absolute;
		top: 30px;
		left: 0;
		width: 100%;
		height: calc(100% - 34px);
		fill: none;
		stroke-linecap: round;
		overflow: visible;
	}
	.still path {
		stroke-width: 2px;
		vector-effect: non-scaling-stroke;
	}
	.still .hair {
		stroke-width: 1px;
	}
	.still .narrow {
		display: none;
	}
	.still .line {
		position: absolute;
		top: 16px;
		bottom: 0;
		left: 50%;
		width: 2px;
		translate: -50% 0;
		background: var(--device-mint);
		box-shadow: 0 0 22px 8px rgb(61 220 151 / 0.22);
	}
	.still .tag {
		position: absolute;
		top: 0;
		left: 50%;
		translate: -50% 0;
		height: 16px;
		padding: 0 6px;
		border-radius: 8px;
		background: var(--device-mint);
		color: var(--ink);
		font-size: 9px;
		font-weight: 500;
		line-height: 16px;
	}
	@media (max-width: 759px) {
		.still .wide {
			display: none;
		}
		.still .narrow {
			display: block;
		}
		.still path {
			stroke-width: 1.5px;
		}
	}

	.legend {
		display: flex;
		justify-content: space-between;
		margin-top: 14px;
		color: var(--ink-3);
	}
	.legend span {
		transition: opacity 0.5s var(--ease-out);
	}
	.legend .dim {
		opacity: 0.35;
	}

	@media (min-width: 760px) {
		.words {
			grid-template-columns: minmax(0, 7fr) minmax(0, 5fr);
			gap: 48px;
			align-items: end;
		}
		.body {
			/* Sits on the headline's baseline, near enough */
			padding-bottom: 0.3em;
		}
	}

	@media (prefers-reduced-motion: reduce) {
		.legend span {
			transition: none;
		}
	}
</style>
