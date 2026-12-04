<!--
	"On your computer": a chat composer beside the device, showing what the keystrokes do. It plays in step with the
	device's screen by reading the player's scene, time and marks every frame, and shows only in the chapters that have
	a computer act (story.ts). Decorative: the chapter text says the same, so it is hidden from assistive tech.
-->
<script lang="ts" module>
	import { CHAPTERS, DICTATION, MISTAKE, type ComputerAct } from '#lib/story.ts';

	interface CardState {
		/** What the text field holds. */
		text: string;
		/** The dictation has gone out as a sent message. */
		sent: boolean;
		/** Keys are arriving: the caret holds still instead of blinking. */
		keys: boolean;
	}

	// When the marks are missing, the moments from the scene scripts (tools/video/scenes), from each scene's start:
	// dictation.scene types from 4.9 s to 6.1 s and the 'type' scene starts at 3.7 s; Send is tapped at 8.2 s and
	// the 'send' scene starts at 7.6 s; in undo.scene the backspaces go out at 4.5 s and its scene starts at 3.4 s.
	const FALLBACK = { typing: 1.2, typed: 2.4, send: 0.6, undo: 1.1 };
	/** How long the backspaces take: the firmware sends them as fast as the link allows, so this is quick. */
	const UNDO_SECONDS = 0.35;

	const DICTATION_KEYS = Array.from(DICTATION);
	const MISTAKE_KEYS = Array.from(MISTAKE);

	function cardAt(
		act: ComputerAct,
		t: number,
		marks: Record<string, number> | undefined,
		settled: boolean
	): CardState {
		switch (act) {
			case 'type': {
				const from = marks?.typing ?? FALLBACK.typing;
				const to = marks?.typed ?? FALLBACK.typed;
				if (settled || t >= to) return { text: DICTATION, sent: false, keys: false };
				if (t < from) return { text: '', sent: false, keys: false };
				const n = Math.ceil((DICTATION_KEYS.length * (t - from)) / (to - from));
				return { text: DICTATION_KEYS.slice(0, n).join(''), sent: false, keys: true };
			}
			case 'send': {
				const at = marks?.send ?? FALLBACK.send;
				return settled || t >= at
					? { text: '', sent: true, keys: false }
					: { text: DICTATION, sent: false, keys: false };
			}
			case 'undo': {
				// The message sent in the chapter before stays in the thread
				const at = marks?.undo ?? FALLBACK.undo;
				if (settled) return { text: '', sent: true, keys: false };
				if (t < at) return { text: MISTAKE, sent: true, keys: false };
				const gone = Math.ceil((MISTAKE_KEYS.length * (t - at)) / UNDO_SECONDS);
				const left = Math.max(0, MISTAKE_KEYS.length - gone);
				return { text: MISTAKE_KEYS.slice(0, left).join(''), sent: true, keys: left > 0 };
			}
		}
	}

	const ACTS = new Set<string>(['type', 'send', 'undo']);
	const isAct = (s: string): s is ComputerAct => ACTS.has(s);
</script>

<script lang="ts">
	import { onMount } from 'svelte';
	import { fade, fly, slide } from 'svelte/transition';
	import { cubicOut } from 'svelte/easing';
	import type { ScreenPlayer } from '#lib/screen/types.ts';
	import { smoothstep } from '#lib/scroll.ts';

	interface Props {
		player: ScreenPlayer | undefined;
		getChapter: () => number;
		reducedMotion: boolean;
	}
	let { player, getChapter, reducedMotion }: Props = $props();

	/** 0–1: how present the card is (opacity, and a little lift). */
	let presence = $state(0);
	let card = $state<CardState>({ text: '', sent: false, keys: false });

	/** Chapter indexes with a computer act. */
	const acting = CHAPTERS.flatMap((c, i) => (c.computer ? [i] : []));

	let el: HTMLDivElement;

	onMount(() => {
		let raf = 0;
		const tick = () => {
			raf = requestAnimationFrame(tick);
			const chapter = getChapter();
			// Fully there within a third of a chapter of an acting chapter, gone by half a chapter away
			const nearest = Math.min(...acting.map((i) => Math.abs(chapter - i)));
			const p = 1 - smoothstep(0.3, 0.48, nearest);
			if (Math.abs(p - presence) > 0.002 || (p === 0) !== (presence === 0)) presence = p;
			if (p === 0) return;

			// The screen decides which act plays and how far in; before the player switches scene, the nearest
			// chapter's act waits at its start
			const near = CHAPTERS[Math.round(Math.min(CHAPTERS.length - 1, Math.max(0, chapter)))];
			let act: ComputerAct | undefined;
			let t = 0;
			if (player && isAct(player.scene)) {
				act = player.scene;
				t = player.time;
			} else act = near.computer;
			if (!act) return;
			const next = cardAt(act, t, player?.marks[act], reducedMotion);
			if (next.text !== card.text || next.sent !== card.sent || next.keys !== card.keys) card = next;
		};
		// Only while the stage is on screen, like the stage's own loop: once the story has scrolled away there is
		// nothing to keep in step, and the page can go idle. The 1px margin makes a stage that only touches the
		// viewport's edge (scrolled to #install, exactly) count as gone; touching counts as intersecting.
		const io = new IntersectionObserver(
			(entries) => {
				const shown = entries[entries.length - 1].isIntersecting;
				if (shown && !raf) raf = requestAnimationFrame(tick);
				else if (!shown && raf) {
					cancelAnimationFrame(raf);
					raf = 0;
				}
			},
			{ rootMargin: '-1px 0px' }
		);
		io.observe(el.parentElement ?? el);
		return () => {
			io.disconnect();
			cancelAnimationFrame(raf);
		};
	});

	// The sent message rises out of the field into the thread; with reduced motion it only fades in
	const open = (node: Element) =>
		reducedMotion ? fade(node, { duration: 0 }) : slide(node, { duration: 360, easing: cubicOut });
	const rise = (node: Element) =>
		reducedMotion ? fade(node, { duration: 150 }) : fly(node, { y: 44, duration: 460, easing: cubicOut, opacity: 0 });
</script>

<div
	bind:this={el}
	class="card"
	aria-hidden="true"
	style:opacity={presence}
	style:visibility={presence === 0 ? 'hidden' : null}
	style:--lift="{reducedMotion ? 0 : (1 - presence) * 14}px"
>
	<p class="caption mono">On your computer</p>
	{#if card.sent}
		<!-- The thread opens (the panel grows upward) as the message rises out of the field -->
		<div class="thread" in:open>
			<p class="bubble" in:rise>{DICTATION}</p>
		</div>
	{/if}
	<div class="field">
		<span class="text">{card.text}<span class="caret" class:keys={card.keys || reducedMotion}></span></span>
	</div>
</div>

<style>
	/* A small chat window on the paper. It is anchored by its bottom edge, so the field holds still and the panel grows
	   upward when a message is sent. Opaque, so it reads over the device's floor shadow. */
	.card {
		position: absolute;
		z-index: 2;
		display: flex;
		flex-direction: column;
		padding: 10px 10px 10px;
		border: var(--hairline);
		border-radius: 18px;
		background: var(--paper-raised);
		box-shadow:
			0 1px 2px rgb(13 13 12 / 0.04),
			0 12px 32px -12px rgb(13 13 12 / 0.16);
		pointer-events: none;
		transform: translate(-50%, var(--lift));
		/* Portrait first: centred under the device (which spans 15–53% of the height), its lower edge at 59%, above
		   the chapter text. Without a message it just overlaps the device's lower edge; a sent message takes it up
		   over the bottom of the screen at most, never its middle. */
		left: 50%;
		bottom: 41svh;
		width: min(360px, calc(100% - 2 * var(--gutter)));
		font-size: 0.875rem;
		line-height: 1.45;
	}
	/* A short viewport in the portrait layout (a small phone, any phone on its side) leaves the device too small for
	   the card to stay off its screen. The chapter text says the same, so the card goes; landscape brings it back. */
	@media (max-height: 600px) {
		.card {
			display: none;
		}
	}

	.caption {
		padding: 0 4px 8px;
		color: var(--ink-3);
		font-size: 0.6875rem;
		line-height: 1;
	}

	.thread {
		display: flex;
		flex-direction: column;
		align-items: flex-end;
	}
	.bubble {
		max-width: 100%;
		margin-bottom: 8px;
		padding: 6px 11px 7px;
		border-radius: 15px 15px 4px 15px;
		background: var(--ink);
		color: var(--paper);
		/* One line on a phone, so the panel climbs no higher over the device than it must */
		font-size: 0.8125rem;
	}

	.field {
		min-height: 38px;
		padding: 8px 12px;
		border-radius: 11px;
		background: var(--paper);
	}
	.text {
		overflow-wrap: anywhere;
	}

	.caret {
		display: inline-block;
		width: 2px;
		height: 1.15em;
		margin-left: 1px;
		vertical-align: -0.2em;
		background: var(--accent-ink);
		animation: blink 1.06s steps(1) infinite;
	}
	.caret.keys {
		animation: none;
	}
	@keyframes blink {
		50% {
			opacity: 0;
		}
	}

	/* Landscape (the shared layout rule): centred under the device, which sits at 68% across the story's box (centred,
	   at most --story-max wide; #lib/layout.ts), near the bottom. 50% + (68% - 50%) of the box's width. */
	@media (min-width: 900px) and (min-aspect-ratio: 11/10) {
		.card {
			display: flex;
			left: calc(50% + 0.18 * min(100%, var(--story-max)));
			bottom: max(16px, 3.5svh);
			width: min(420px, 32vw);
			font-size: 0.9375rem;
		}
		.field {
			min-height: 42px;
			padding: 9px 13px;
		}
		.bubble {
			max-width: 92%;
			padding: 7px 12px 8px;
			border-radius: 16px 16px 4px 16px;
			font-size: inherit;
		}
	}
</style>
