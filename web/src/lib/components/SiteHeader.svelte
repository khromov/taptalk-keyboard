<!--
	The wordmark and two links, fixed over the page. Transparent over the story, where the chapter text has faded by the
	time it reaches the top; once the story has scrolled by, it takes the paper behind it so the install steps
	never run under it.
-->
<script lang="ts">
	interface Props {
		/** The story has scrolled out from under the header. */
		solid: boolean;
	}
	let { solid }: Props = $props();
</script>

<svelte:head>
	<!-- Without scripts nothing marks the header solid, so it always has the paper behind it -->
	<noscript><style>.site-header { background: #f3f3ef; box-shadow: 0 1px 0 #d6d6cf; }</style></noscript>
</svelte:head>

<header class="site-header" class:solid>
	<a class="wordmark display" href="./" aria-label="VocaKey, back to the top">VocaKey</a>
	<nav aria-label="Site">
		<a class="link" href="https://github.com/khromov/vocakey">GitHub</a>
		<a class="install" href="#install">Install</a>
	</nav>
</header>

<style>
	header {
		position: fixed;
		inset: 0 0 auto 0;
		z-index: 20;
		height: var(--header-h);
		padding: 0 var(--gutter);
		padding-top: env(safe-area-inset-top);
		display: flex;
		align-items: center;
		justify-content: space-between;
		gap: 16px;
		transition:
			background-color 0.3s ease,
			box-shadow 0.3s ease;
	}
	header.solid {
		background: color-mix(in srgb, var(--paper) 88%, transparent);
		-webkit-backdrop-filter: blur(12px) saturate(1.2);
		backdrop-filter: blur(12px) saturate(1.2);
		box-shadow: 0 1px 0 var(--rule);
	}

	.wordmark {
		font-size: calc(1.5rem * var(--display-scale-small));
		letter-spacing: var(--display-tracking-small);
		line-height: 1;
		text-decoration: none;
		/* Optical alignment: the cap height sits on the nav's centre line */
		padding-bottom: 2px;
	}

	nav {
		display: flex;
		align-items: center;
		gap: 6px;
		font-size: 0.875rem;
		font-weight: 550;
	}
	nav a {
		display: inline-flex;
		align-items: center;
		height: 36px;
		padding: 0 14px;
		border-radius: 999px;
		text-decoration: none;
	}
	.link:hover {
		text-decoration: underline;
	}
	.install {
		background: var(--ink);
		color: var(--paper);
		transition: transform 0.2s var(--ease-out);
	}
	.install:hover {
		transform: translateY(-1px);
	}
	@media (prefers-reduced-motion: reduce) {
		.install:hover {
			transform: none;
		}
	}
</style>
