// The scroll position as one number, `chapter` (story.ts): 0 when step 0's centre is at the viewport's centre, 1 when
// step 1's is, fractions in between, clamped to [0, last step].
//
// The step centres are measured on resize (and when the page's size changes), so a scroll only reads scrollY: no
// layout work per frame. Scroll and resize are passive and throttled to one update per animation frame.

export interface ChapterTracker {
	/** The latest value. A plain property, mutated in place, cheap to read every frame (the 3D stage does). */
	readonly chapter: number;
	/**
	 * Svelte's store contract, so a component can follow the value (`$tracker` or a manual subscribe). `run` is called
	 * at once with the current value, then at most once per animation frame while it changes.
	 */
	subscribe(run: (chapter: number) => void): () => void;
	/** Measure the steps again, for layout changes the observers cannot see. */
	measure(): void;
	destroy(): void;
}

/** Steps are the elements with a data-step attribute under `root`, in document order. */
export function trackChapter(root: ParentNode = document): ChapterTracker {
	const subscribers = new Set<(chapter: number) => void>();
	/** Each step's centre, in page coordinates (scrollY + viewport offset). */
	let centres: number[] = [];
	let frame = 0;
	let measureNext = true;

	const state = {
		chapter: 0,
		subscribe(run: (chapter: number) => void) {
			subscribers.add(run);
			run(state.chapter);
			return () => subscribers.delete(run);
		},
		measure() {
			measureNext = true;
			schedule();
		},
		destroy() {
			cancelAnimationFrame(frame);
			removeEventListener('scroll', schedule);
			removeEventListener('resize', remeasure);
			observer?.disconnect();
			subscribers.clear();
		}
	};

	function measure() {
		const steps = root.querySelectorAll<HTMLElement>('[data-step]');
		const y = scrollY;
		centres = Array.from(steps, (el) => {
			const r = el.getBoundingClientRect();
			return y + r.top + r.height / 2;
		});
	}

	function compute(): number {
		const n = centres.length;
		if (n === 0) return 0;
		const mid = scrollY + innerHeight / 2;
		if (mid <= centres[0]) return 0;
		for (let i = 0; i < n - 1; i++) {
			const a = centres[i];
			const b = centres[i + 1];
			if (mid < b) return i + (mid - a) / (b - a || 1);
		}
		return n - 1;
	}

	function update() {
		frame = 0;
		if (measureNext) {
			measure();
			measureNext = false;
		}
		const next = compute();
		// Sub-pixel scrolls change nothing anyone can see
		if (Math.abs(next - state.chapter) < 1e-4) return;
		state.chapter = next;
		for (const run of subscribers) run(next);
	}

	function schedule() {
		if (!frame) frame = requestAnimationFrame(update);
	}

	function remeasure() {
		measureNext = true;
		schedule();
	}

	addEventListener('scroll', schedule, { passive: true });
	addEventListener('resize', remeasure, { passive: true });
	// Fonts arriving, the mobile URL bar settling and the like change the page's height without a window resize
	const observer = typeof ResizeObserver === 'function' ? new ResizeObserver(remeasure) : undefined;
	observer?.observe(document.body);

	measure();
	measureNext = false;
	state.chapter = compute();
	return state;
}

/** 0 → 0, 1 → 1, eased at both ends; `edge0`/`edge1` bound the ramp. */
export function smoothstep(edge0: number, edge1: number, x: number): number {
	const t = Math.min(1, Math.max(0, (x - edge0) / (edge1 - edge0)));
	return t * t * (3 - 2 * t);
}
