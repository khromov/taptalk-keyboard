<script lang="ts">
	const REPO = 'https://github.com/khromov/vocakey';
	const LINKS = [
		{ label: 'GitHub', href: REPO },
		{ label: 'Hardware', href: `${REPO}/blob/main/docs/hardware.md` },
		{ label: 'Security', href: `${REPO}/blob/main/docs/security.md` },
		{ label: 'Custom endpoints', href: `${REPO}/blob/main/docs/custom-endpoints.md` }
	];
</script>

<footer>
	<div class="wrap">
		<p class="wordmark display">VocaKey</p>
		<nav aria-label="Project">
			<ul>
				{#each LINKS as link (link.href)}
					<li><a href={link.href}>{link.label}</a></li>
				{/each}
			</ul>
		</nav>
		<p class="credit mono">
			Based on <a href="https://github.com/jrfferreira/taptalk-keyboard">TapTalk Keyboard</a> by João Ferreira
		</p>
	</div>
</footer>

<style>
	footer {
		position: relative;
		z-index: 1;
		background: var(--paper);
		padding: 0 var(--gutter) max(32px, env(safe-area-inset-bottom));
	}
	.wrap {
		padding-top: 28px;
		border-top: 1px solid var(--ink);
		display: grid;
		grid-template-columns: minmax(0, 1fr);
		gap: 18px;
		align-items: baseline;
	}
	.wordmark {
		font-size: calc(var(--display-scale-small) * 1.75rem);
		letter-spacing: var(--display-tracking-small);
		line-height: 1;
	}
	ul {
		display: flex;
		flex-wrap: wrap;
		gap: 6px 22px;
		font-size: 0.9375rem;
		font-weight: 500;
	}
	a {
		text-decoration: none;
	}
	a:hover {
		text-decoration: underline;
	}
	.credit {
		color: var(--ink-3);
	}
	.credit a {
		color: var(--ink-2);
		text-decoration: underline;
	}

	@media (min-width: 760px) {
		.wrap {
			grid-template-columns: auto 1fr auto;
			gap: 32px;
		}
		ul {
			justify-content: center;
		}
	}
</style>
