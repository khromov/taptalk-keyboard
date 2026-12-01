// Without WebGL: the player's canvas goes into the flat CSS device as its screen, and is still played by the scroll.
import type { ScreenPlayer } from '#lib/screen/types.ts';

/** Puts `player.canvas` in `slot`, switches it on and drives it every frame. Returns the stop function. */
export function runFallback(
	slot: HTMLElement,
	player: ScreenPlayer,
	getChapter: () => number,
	reducedMotion: boolean
): () => void {
	slot.appendChild(player.canvas);
	let raf = 0;
	let last = performance.now();
	let stopped = false;
	// No spin to wait for: a moment's dark screen with motion, none without.
	const delay = reducedMotion ? 0 : 400;
	player.ready
		.catch(() => undefined)
		.then(() => setTimeout(() => !stopped && player.powerOn(), delay));
	const frame = (now: number): void => {
		raf = requestAnimationFrame(frame);
		const dt = Math.min(Math.max((now - last) / 1000, 0), 0.1);
		last = now;
		const chapter = getChapter();
		player.update(Number.isFinite(chapter) ? chapter : 0, dt);
	};
	raf = requestAnimationFrame(frame);
	return () => {
		stopped = true;
		cancelAnimationFrame(raf);
		player.canvas.remove();
	};
}
