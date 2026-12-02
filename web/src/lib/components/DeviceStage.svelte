<!--
	The 3D device for the scroll story. Fills its positioned parent (the sticky, full-viewport stage) with a transparent
	canvas; the device sits where the shared layout rule says (stage/framing.ts). Without WebGL it falls back to a flat
	CSS device at the same place, with the player's canvas as its screen. Decorative: hidden from assistive tech.
-->
<script lang="ts">
	import { onMount, tick } from 'svelte';
	import type { ScreenPlayer } from '#lib/screen/types.ts';
	import { createStage, type StageHandle } from '#lib/stage/stage.ts';
	import { runFallback } from '#lib/stage/fallback.ts';

	interface Props {
		player: ScreenPlayer;
		/** The scroll position as a chapter number (story.ts), read every frame. */
		getChapter: () => number;
		reducedMotion: boolean;
	}
	let { player, getChapter, reducedMotion }: Props = $props();

	let host: HTMLDivElement;
	let screenSlot: HTMLDivElement | undefined = $state();
	let fallback = $state(false);
	let stage: StageHandle | null = null;

	onMount(() => {
		// A stage that fails to start (createStage has given its context back) costs only the 3D: thrown out of
		// onMount, the error would replace the whole page with SvelteKit's error page.
		try {
			stage = createStage(host, { player, getChapter, reducedMotion });
		} catch (err) {
			console.error('The 3D stage did not start', err);
			stage = null;
		}
		if (stage) return () => stage?.destroy();

		fallback = true;
		let stop: (() => void) | undefined;
		let gone = false;
		tick().then(() => {
			if (!gone && screenSlot) stop = runFallback(screenSlot, player, getChapter, reducedMotion);
		});
		return () => {
			gone = true;
			stop?.();
		};
	});

	$effect(() => {
		stage?.setReducedMotion(reducedMotion);
	});
</script>

<div class="stage" bind:this={host} aria-hidden="true">
	{#if fallback}
		<div class="flat-device">
			<div class="flat-glass"></div>
			<div class="flat-screen" bind:this={screenSlot}></div>
		</div>
	{/if}
</div>

<style>
	.stage {
		position: absolute;
		inset: 0;
		overflow: hidden;
		pointer-events: none;
		container-type: size;
	}

	.stage :global(.stage-canvas) {
		display: block;
		width: 100%;
		height: 100%;
		opacity: 0;
		transition: opacity 0.5s var(--ease-out, ease-out);
	}
	.stage :global(.stage-canvas.is-shown) {
		opacity: 1;
	}

	/*
	 * The fallback, framed by the same rule as the 3D device (stage/framing.ts): portrait, centred at 34 % of the height
	 * and 38 % of it tall, no wider than 58 % of the width; landscape, at 68 % / 50 % and 58 % of the height tall.
	 * 37.6 × 45.2 mm case, a 28.70 × 34.94 mm display centred in it.
	 */
	.flat-device {
		position: absolute;
		left: 50%;
		top: 34%;
		height: min(38cqh, 58cqw * 45.2 / 37.6);
		aspect-ratio: 37.6 / 45.2;
		translate: -50% -50%;
		border-radius: 22.6% / 18.8%;
		background: linear-gradient(160deg, #2a2a2d 0%, #121214 38%, #0b0b0c 100%);
		box-shadow:
			inset 0 1px 0 rgb(255 255 255 / 0.12),
			0 2.2cqh 3cqh -1.6cqh rgb(0 0 0 / 0.45);
	}
	@container (min-width: 900px) and (min-aspect-ratio: 11 / 10) {
		.flat-device {
			left: 68%;
			top: 50%;
			height: 58cqh;
		}
	}
	.flat-glass {
		position: absolute;
		inset: 4.98% 5.98%;
		border-radius: 18.9% / 15.4%;
		background: linear-gradient(150deg, #1b1b1e 0%, #050506 45%);
	}
	.flat-screen {
		position: absolute;
		left: 50%;
		top: 50%;
		width: 76.33%;
		height: 77.3%;
		translate: -50% -50%;
		border-radius: 11.95% / 9.82%;
		overflow: hidden;
		background: #000;
	}
	.flat-screen :global(canvas) {
		display: block;
		width: 100%;
		height: 100%;
	}
</style>
