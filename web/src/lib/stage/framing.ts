// The shared layout rule: where the device sits in the sticky, full-viewport stage, so the page's text and the device
// never collide. The page's CSS follows the same rule (DeviceStage.svelte's fallback mirrors these numbers too).

export interface Framing {
	landscape: boolean;
	/** The device's centre, as fractions of the stage's width and height. */
	cx: number;
	cy: number;
	/** The device's height, as a fraction of the stage's height ... */
	height: number;
	/** ... unless that would make it wider than this fraction of the stage's width. */
	maxWidth: number;
}

/** Landscape: at least 900 px wide and 1.1 times wider than tall. Text on the left, the device on the right. */
export function isLandscape(w: number, h: number): boolean {
	return w >= 900 && w / h >= 1.1;
}

export function framing(w: number, h: number): Framing {
	return isLandscape(w, h)
		? { landscape: true, cx: 0.68, cy: 0.5, height: 0.58, maxWidth: 0.5 }
		: { landscape: false, cx: 0.5, cy: 0.34, height: 0.38, maxWidth: 0.58 };
}
