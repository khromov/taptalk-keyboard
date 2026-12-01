<script lang="ts">
	// Every theme's face is declared; a browser downloads only the faces the page actually uses.
	import '@fontsource-variable/inter/wght.css';
	import '@fontsource-variable/geist-mono';
	import '@fontsource-variable/inter-tight';
	import '@fontsource-variable/archivo/wdth.css';
	import '@fontsource/anton/400.css';
	import '@fontsource/instrument-serif/400.css';
	import '@fontsource/instrument-serif/400-italic.css';
	import '#lib/styles/tokens.css';
	import '#lib/styles/typography.css';
	import '#lib/styles/base.css';
	// The hero's faces, preloaded so its first paint is already in the right type
	import interLatin from '@fontsource-variable/inter/files/inter-latin-wght-normal.woff2?url';
	import interTightLatin from '@fontsource-variable/inter-tight/files/inter-tight-latin-wght-normal.woff2?url';
	import type { LayoutProps } from './$types';

	let { children }: LayoutProps = $props();

	const SITE = 'https://khromov.github.io/vocakey/';
	const TITLE = 'VocaKey: speak, and it types';
	const DESCRIPTION =
		'A little keyboard you talk to. Hold the button, speak, let go, and your words are typed into any app over USB or Bluetooth.';
</script>

<svelte:head>
	<title>{TITLE}</title>
	<meta name="description" content={DESCRIPTION} />
	<link rel="canonical" href={SITE} />
	<link rel="preload" as="font" type="font/woff2" crossorigin="anonymous" href={interTightLatin} />
	<link rel="preload" as="font" type="font/woff2" crossorigin="anonymous" href={interLatin} />
	<meta property="og:type" content="website" />
	<meta property="og:site_name" content="VocaKey" />
	<meta property="og:title" content={TITLE} />
	<meta property="og:description" content={DESCRIPTION} />
	<meta property="og:url" content={SITE} />
	<meta property="og:image" content="{SITE}og.png" />
	<meta property="og:image:width" content="1200" />
	<meta property="og:image:height" content="630" />
	<meta property="og:image:alt" content="VocaKey: a small black touchscreen keyboard. Speak, and it types." />
	<meta name="twitter:card" content="summary_large_image" />
</svelte:head>

{@render children()}
