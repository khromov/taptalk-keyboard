<!--
	Compares the four type themes (typography.css). Shown in development, or when the URL asks for it with ?type= or
	?compare; visitors otherwise never see it. app.html applies the theme before first paint; this keeps the choice in
	localStorage ("vocakey.type") and in the URL (?type=), so a link shows the same face.
-->
<script lang="ts" module>
	export const TYPES = ['grotesk', 'wide', 'condensed', 'serif'] as const;
	export type TypeTheme = (typeof TYPES)[number];
	const KEY = 'vocakey.type';
</script>

<script lang="ts">
	import { onMount } from 'svelte';

	let visible = $state(false);
	let current = $state<TypeTheme>('grotesk');

	onMount(() => {
		const params = new URLSearchParams(location.search);
		visible = import.meta.env.DEV || params.has('type') || params.has('compare');
		const set = document.documentElement.dataset.type;
		if (isTheme(set)) current = set;
	});

	function isTheme(value: string | null | undefined): value is TypeTheme {
		return (TYPES as readonly string[]).includes(value ?? '');
	}

	function choose(theme: TypeTheme) {
		current = theme;
		document.documentElement.dataset.type = theme;
		try {
			localStorage.setItem(KEY, theme);
		} catch {
			// Storage can be blocked; the URL still carries the choice
		}
		const url = new URL(location.href);
		url.searchParams.set('type', theme);
		history.replaceState(history.state, '', url);
		// The headline sizes change, so the steps' centres move
		dispatchEvent(new Event('resize'));
	}

	const label = (t: TypeTheme) => t[0].toUpperCase() + t.slice(1);
</script>

{#if visible}
	<div class="switcher mono" role="group" aria-label="Typeface">
		<span class="title">Type</span>
		{#each TYPES as t, i (t)}
			{#if i > 0}<span class="dot" aria-hidden="true">·</span>{/if}
			<button type="button" aria-pressed={current === t} onclick={() => choose(t)}>{label(t)}</button>
		{/each}
	</div>
{/if}

<style>
	/* Portrait: just under the header, above the device, clear of the chapter text at the bottom */
	.switcher {
		position: fixed;
		left: 50%;
		top: calc(var(--header-h) + env(safe-area-inset-top));
		transform: translateX(-50%);
		z-index: 50;
		display: flex;
		align-items: center;
		gap: 4px;
		padding: 6px 8px 6px 14px;
		border-radius: 999px;
		background: var(--ink);
		color: var(--paper);
		box-shadow: 0 6px 24px rgb(0 0 0 / 0.18);
		max-width: calc(100vw - 24px);
		overflow-x: auto;
		scrollbar-width: none;
	}
	.title {
		margin-right: 8px;
		color: #a9a9a1;
	}
	.dot {
		color: #6f6f68;
	}
	button {
		appearance: none;
		border: 0;
		background: none;
		padding: 4px 6px;
		border-radius: 999px;
		cursor: pointer;
		color: #c9c9c1;
		font: inherit;
		letter-spacing: inherit;
		white-space: nowrap;
	}
	button:hover {
		color: var(--paper);
	}
	button[aria-pressed='true'] {
		background: var(--paper);
		color: var(--ink);
	}
	button:focus-visible {
		outline-color: var(--paper);
	}

	/* Landscape: the bottom-left corner, which the layout leaves empty */
	@media (min-width: 900px) and (min-aspect-ratio: 11/10) {
		.switcher {
			left: max(12px, env(safe-area-inset-left));
			top: auto;
			bottom: max(12px, env(safe-area-inset-bottom));
			transform: none;
		}
	}
</style>
