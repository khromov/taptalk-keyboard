<!--
	The page: a scroll story over a sticky 3D stage, then the install steps.

	Layout contract with the stage (DeviceStage): the stage is a sticky, full-viewport box whose canvas covers it, and
	the chapter text scrolls over it. Landscape (at least 900px wide and 1.1:1): text in a left column, from the gutter
	to 46% of the width; the device is centred at 68% across. Otherwise: the device is in the upper part of the viewport
	and the text sits in the bottom 44%.
-->
<script lang="ts">
	import { onMount } from 'svelte';
	import { CHAPTERS } from '#lib/story.ts';
	import type { ScreenPlayer } from '#lib/screen/types.ts';
	import { createScreenPlayer } from '#lib/screen/player.ts';
	import { trackChapter, smoothstep, type ChapterTracker } from '#lib/scroll.ts';
	import DeviceStage from '#lib/components/DeviceStage.svelte';
	import ComputerCard from '#lib/components/ComputerCard.svelte';
	import Headline from '#lib/components/Headline.svelte';
	import InstallSection from '#lib/components/InstallSection.svelte';
	import Callouts from '#lib/components/Callouts.svelte';
	import SiteHeader from '#lib/components/SiteHeader.svelte';
	import SiteFooter from '#lib/components/SiteFooter.svelte';
	import TypeSwitcher from '#lib/components/TypeSwitcher.svelte';

	const TOTAL = String(CHAPTERS.length).padStart(2, '0');

	// The player is an outside object with getters: kept raw, never proxied
	let player = $state.raw<ScreenPlayer>();
	let chapter = $state(0);
	/** Scripts are running: before this the server-rendered text shows as it is, every step fully visible. */
	let live = $state(false);
	let reducedMotion = $state(false);
	let headerSolid = $state(false);
	let story: HTMLElement;

	let tracker: ChapterTracker | undefined;
	const getChapter = () => tracker?.chapter ?? 0;

	onMount(() => {
		// Followed live: someone the motion bothers turns the setting on without reloading. The screen player keeps the
		// mode it started in (its playback is content, not decoration); the stage and the text slides follow.
		const motion = matchMedia('(prefers-reduced-motion: reduce)');
		reducedMotion = motion.matches;
		const onMotion = (e: MediaQueryListEvent) => (reducedMotion = e.matches);
		motion.addEventListener('change', onMotion);
		tracker = trackChapter(story);
		const stop = tracker.subscribe((c) => (chapter = c));
		// The story reads fine without the device, so a player that cannot start costs only the stage
		let screen: ScreenPlayer | undefined;
		try {
			screen = createScreenPlayer({ reducedMotion });
		} catch (err) {
			console.error('The device screen did not start', err);
		}
		player = screen;
		live = true;

		// The header takes the paper behind it once the story has scrolled out from under it
		let frame = 0;
		const header = () => {
			frame = 0;
			headerSolid = story.getBoundingClientRect().bottom < 64; // --header-h
		};
		const onScroll = () => (frame ||= requestAnimationFrame(header));
		addEventListener('scroll', onScroll, { passive: true });
		header();

		return () => {
			motion.removeEventListener('change', onMotion);
			stop();
			tracker?.destroy();
			removeEventListener('scroll', onScroll);
			cancelAnimationFrame(frame);
			screen?.dispose();
		};
	});

	/**
	 * A step's text is held in place (sticky) while its chapter is within a quarter of the scroll position, and fades
	 * over the next stretch, so neighbouring steps never show together. It also slides a little: up from below as it
	 * arrives, on up as it leaves. Faded text stays in the accessibility tree (opacity only): it carries the story.
	 */
	function copyStyle(i: number, c: number) {
		const d = c - i;
		const opacity = 1 - smoothstep(0.14, 0.4, Math.abs(d));
		const slide = reducedMotion ? 0 : -Math.max(-0.5, Math.min(0.5, d)) * 64;
		return { opacity, slide };
	}
</script>

<SiteHeader solid={headerSolid} />

<main>
	<section class="story" bind:this={story} aria-label="What it does">
		<div class="stage" aria-hidden="true">
			{#if player}
				<DeviceStage {player} {getChapter} {reducedMotion} />
				<ComputerCard {player} {getChapter} {reducedMotion} />
			{/if}
		</div>

		<div class="steps">
			{#each CHAPTERS as ch, i (ch.id)}
				{@const s = live ? copyStyle(i, chapter) : undefined}
				<article class="step" data-step={i} aria-labelledby="chapter-{ch.id}">
					<div class="rail">
						<div
							class="copy"
							class:hero={i === 0}
							style:opacity={s?.opacity}
							style:--slide={s ? `${s.slide}px` : null}
						>
							<div class="meta mono" aria-hidden="true">
								<p class="counter"><span class="now">{String(i + 1).padStart(2, '0')}</span> / {TOTAL}</p>
								{#if i === 0}<p class="hint">(Scroll)</p>{/if}
							</div>
							<Headline text={ch.headline} level={i === 0 ? 1 : 2} id="chapter-{ch.id}" />
							<p class="lede">{ch.body}</p>
						</div>
					</div>
				</article>
			{/each}
		</div>
	</section>

	<InstallSection />
	<Callouts />
</main>

<SiteFooter />
<TypeSwitcher />

<style>
	/*
	 * Portrait first. The step text sits in the bottom 44% of the viewport (the device is above it), bottom-aligned.
	 * --copy-top/--copy-h: where a step's text is held while its chapter is current. --dwell: how far either side of
	 * the centred position it stays held (a quarter of a step).
	 */
	.story {
		position: relative;
		--copy-top: 56svh;
		--copy-h: 44svh;
		--dwell: 25svh;
	}

	.stage {
		position: sticky;
		top: 0;
		height: 100svh;
		overflow: clip;
	}

	.steps {
		position: relative;
		z-index: 1;
		margin-top: -100svh;
		/* The stage under the text keeps its pointer events; only the text itself takes them */
		pointer-events: none;
	}

	.step {
		position: relative;
		height: 100svh;
	}

	/* The sticky text's track: it spans the held position plus a dwell either side, so the text stays put for half a
	   step around the moment its step is centred. The last one has no dwell after, so it leaves with the stage. */
	.rail {
		position: absolute;
		inset-inline: 0;
		top: calc(var(--copy-top) - var(--dwell));
		height: calc(var(--copy-h) + 2 * var(--dwell));
	}
	.step:last-child .rail {
		height: calc(var(--copy-h) + var(--dwell));
	}

	.copy {
		position: sticky;
		top: var(--copy-top);
		height: var(--copy-h);
		padding: 0 var(--gutter) max(22px, 3svh, env(safe-area-inset-bottom));
		display: flex;
		flex-direction: column;
		justify-content: flex-end;
		pointer-events: auto;
		container-type: inline-size;
		transform: translateY(var(--slide, 0px));
	}

	.meta {
		display: flex;
		justify-content: space-between;
		align-items: baseline;
		gap: 16px;
		color: var(--ink-3);
		margin-bottom: clamp(10px, 2svh, 22px);
	}
	.now {
		color: var(--ink);
	}

	/* As wide as the column allows (the theme's scale evens out the faces' widths), but never taller than the space
	   for it: the height cap may grow only a little with the scale, or the serif's tall lines would crowd the device */
	.copy :global(.headline) {
		font-size: min(calc(var(--display-scale) * 24cqi), calc(min(var(--display-scale), 1.1) * 10.5svh));
		text-wrap: balance;
		/* The display face's tight leading clips accents and descenders without a little room */
		padding-block: 0.04em;
	}

	.lede {
		margin-top: clamp(12px, 2.2svh, 26px);
		max-width: 24rem;
		color: var(--ink-2);
		font-size: 0.96875rem;
		line-height: 1.5;
		text-wrap: pretty;
	}

	/* Landscape (the shared layout rule): a left column, vertically centred; the device is on the right */
	@media (min-width: 900px) and (min-aspect-ratio: 11/10) {
		.story {
			--copy-top: 14svh;
			--copy-h: 72svh;
		}
		.copy {
			width: calc(46vw - var(--gutter));
			margin-left: var(--gutter);
			padding: 0;
			justify-content: center;
		}
		.copy :global(.headline) {
			font-size: min(calc(var(--display-scale) * 24cqi), calc(min(var(--display-scale), 1.1) * 16svh));
		}
		.lede {
			font-size: 1.0625rem;
			max-width: 26rem;
		}
	}

	/* The first screen comes in as the device powers on */
	.hero > :global(*) {
		animation: rise 1.1s var(--ease-out) both;
	}
	.hero > :global(:nth-child(2)) {
		animation-delay: 0.08s;
	}
	.hero > :global(:nth-child(3)) {
		animation-delay: 0.2s;
	}
	@keyframes rise {
		from {
			opacity: 0;
			transform: translateY(28px);
		}
	}
	@keyframes appear {
		from {
			opacity: 0;
		}
	}

	@media (prefers-reduced-motion: reduce) {
		.hero > :global(*) {
			animation: appear 0.3s ease-out both;
		}
	}
</style>
