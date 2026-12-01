<!-- STUB, replaced by the real three.js stage. Same props as the real one. -->
<script lang="ts">
	import type { ScreenPlayer } from '#lib/screen/types.ts';

	interface Props {
		player: ScreenPlayer;
		/** The scroll position as a chapter number (story.ts), read every frame. */
		getChapter: () => number;
		reducedMotion: boolean;
	}
	let { player, getChapter, reducedMotion }: Props = $props();
</script>

<div class="stub" aria-hidden="true"></div>

<style>
	.stub {
		position: absolute;
		inset: 0;
	}
</style>
