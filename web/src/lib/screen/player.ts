// STUB, replaced by the real player (frames cut from the firmware captures). It satisfies the interface so the page
// and the stage can be built and looked at before the real one exists.
import { CHAPTERS, type ScreenScene } from '#lib/story.ts';
import type { ScreenPlayer, ScreenPlayerOptions } from './types.ts';

export function createScreenPlayer(_opts: ScreenPlayerOptions): ScreenPlayer {
	const canvas = document.createElement('canvas');
	canvas.width = 736;
	canvas.height = 896;
	const g = canvas.getContext('2d')!;
	let scene: ScreenScene = 'boot';
	let time = 0;
	let on = false;
	let drawn = '';
	return {
		canvas,
		ready: Promise.resolve(),
		powerOn() {
			on = true;
			time = 0;
		},
		update(chapter, dt) {
			const s = CHAPTERS[Math.max(0, Math.min(CHAPTERS.length - 1, Math.round(chapter)))].screen;
			if (s !== scene) (scene = s), (time = 0);
			else time += dt;
			const key = `${on}:${scene}`;
			if (key === drawn) return false;
			drawn = key;
			g.fillStyle = '#000';
			g.fillRect(0, 0, 736, 896);
			if (on) {
				g.fillStyle = '#3ddc97';
				g.font = '600 64px system-ui';
				g.textAlign = 'center';
				g.fillText(scene, 368, 448);
			}
			return true;
		},
		get scene() {
			return scene;
		},
		get time() {
			return time;
		},
		marks: {},
		still: () => '',
		dispose() {}
	};
}
