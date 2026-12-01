import type { ScreenScene } from '#lib/story.ts';

/**
 * What the device's screen shows. The page creates one, the 3D stage drives it from its animation loop and uploads its
 * canvas as the screen's texture, and the "on your computer" card reads `scene`/`time`/`marks` to keep in step.
 *
 * Playback is time-based, started by the scroll: when the nearest chapter changes, that chapter's scene plays from its
 * start at real speed and holds its last frame. Before `powerOn()` the screen is dark glass.
 */
export interface ScreenPlayer {
	/** 736 × 896 (the 368 × 448 panel at 2×): the screen texture's source. */
	readonly canvas: HTMLCanvasElement;
	/** Resolves once the manifest and the first scene's frames are loaded. */
	readonly ready: Promise<void>;
	/** Switch the screen on: the boot scene plays. The stage calls this when its intro reaches that moment. */
	powerOn(): void;
	/**
	 * Every animation frame, from the stage's loop. `chapter` is the scroll position (story.ts), `dt` the seconds since
	 * the last call. Returns true when the canvas changed and the texture needs uploading.
	 */
	update(chapter: number, dt: number): boolean;
	/** The scene playing now, and how far into it, in seconds. */
	readonly scene: ScreenScene;
	readonly time: number;
	/**
	 * Named moments in each scene, in seconds from its start, for the computer card:
	 * type: { typing, typed } · send: { send } · undo: { undo } · usb: { plugged } · pair: { connected }
	 */
	readonly marks: Partial<Record<ScreenScene, Record<string, number>>>;
	/** One still per scene (its resting frame), as an image URL, for places that show the screen in 2D. */
	still(scene: ScreenScene): string;
	dispose(): void;
}

export interface ScreenPlayerOptions {
	/** prefers-reduced-motion: no playback, each scene shows its resting frame (with a short cross-fade). */
	reducedMotion: boolean;
}
