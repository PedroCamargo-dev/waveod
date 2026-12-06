<!--
  The confirmation sheet for modules about to go into the pedal's library, shared by the effects screen and the
  community's library tab: what each file is, whether it replaces an installed module, and install/cancel.
-->
<script lang="ts">
  import Icon from './Icon.svelte';
  import { menuInfo } from '../lib/menus';
  import { effects, kb } from '../lib/fx.svelte';
  import { t } from '../lib/i18n.svelte';
  import type { ModulePick } from '../lib/types';

  let { picks, title, hint, hintError = '', note = '', installLabel, onInstall, onCancel }: {
    picks: ModulePick[]; title: string; hint: string; hintError?: string; note?: string; installLabel: string;
    onInstall: () => void; onCancel: () => void;
  } = $props();

  const good = $derived(picks.filter((p) => !p.error));
  function take(node: HTMLElement) {
    const el = node.querySelector<HTMLElement>('footer .primary');
    (el ?? node).focus();
  }
  function key(e: KeyboardEvent) {
    if (e.key === 'Escape') {
      e.stopPropagation();
      onCancel();
    }
  }
</script>

<div class="veil" role="presentation" onclick={onCancel}></div>
<div class="sheet" role="dialog" aria-modal="true" aria-labelledby="module-sheet-title" tabindex="-1" onkeydown={key} use:take>
  <h3 id="module-sheet-title">{title}</h3>
  <ul>
    {#each picks as p (p.slug ?? p.path ?? p.file)}
      {@const mi = p.menu !== undefined ? menuInfo(p.menu) : null}
      {@const old = effects.installed(p.id)}
      <li class:bad={!!p.error} style:--c={mi?.color ?? 'var(--error)'}>
        <span class="ic">{#if mi}<Icon name={mi.icon} size={18} stroke={2} />{:else}<Icon name="close" size={18} stroke={2} />{/if}</span>
        <div class="txt">
          <b>{p.error ? p.file : p.name}</b>
          <small>{p.error ? p.error : t('fx.pick_info', { menu: `${mi?.name}${p.category ? ` · ${p.category}` : ''}`,
                                                          knobs: p.params?.length ?? 0, size: kb(p.size ?? 0), file: p.file })}</small>
        </div>
        {#if !p.error}<span class="state" class:replace={!!old}>{old ? t('fx.replaces') : t('fx.new')}</span>{/if}
      </li>
    {/each}
  </ul>
  <p class="hint">{hint} {#if good.length < picks.length}{hintError}{/if}{#if note} {note}{/if}</p>
  <footer>
    <button onclick={onCancel}>{t('common.cancel')}</button>
    <button class="primary" disabled={!good.length} onclick={onInstall}>{installLabel}</button>
  </footer>
</div>

<style>
  .veil { position: fixed; inset: 0; z-index: 60; background: rgba(5, 5, 4, 0.62); }
  .sheet {
    position: fixed; z-index: 61; left: 50%; top: 45%; transform: translate(-50%, -50%);
    width: min(620px, calc(100vw - 48px)); max-height: calc(100vh - 48px); overflow-y: auto;
    padding: 20px 22px 18px; border-radius: 14px; background: var(--raised); border: 1px solid var(--border-off);
    box-shadow: var(--float-shadow);
  }
  .sheet:focus { outline: none; }
  .sheet h3 { margin: 0 0 12px; font: 700 22px var(--f-display); }
  .sheet ul { list-style: none; margin: 0 0 12px; padding: 0; }
  .sheet li { display: flex; align-items: center; gap: 12px; padding: 9px 0; border-top: 1px solid var(--line); }
  .sheet li:last-child { border-bottom: 1px solid var(--line); }
  .ic { width: 34px; height: 34px; display: grid; place-items: center; border-radius: 9px; border: 2px solid var(--c); color: var(--c); flex: none; }
  .txt { flex: 1; min-width: 0; display: flex; flex-direction: column; }
  .txt b { font: 600 16px var(--f-display); }
  .txt small { font-size: 12.5px; color: var(--label); white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
  .bad .txt small { color: #ffb3b0; white-space: normal; }
  .state { font: 600 11.5px var(--f-display); letter-spacing: 0.05em; text-transform: uppercase; color: var(--ok); white-space: nowrap; }
  .state.replace { color: #f6c15a; }
  .hint { margin: 0 0 14px; font-size: 13px; color: var(--label); line-height: 1.5; }
  .sheet footer { display: flex; justify-content: flex-end; gap: 8px; }
  .sheet footer button {
    display: flex; align-items: center; gap: 7px; height: 36px; padding: 0 14px; border-radius: var(--r-sm);
    border: 1px solid var(--border-off); font: 600 15px var(--f-display);
  }
  .sheet footer button:not(.primary):hover { background: var(--track); }
  .sheet footer button.primary {
    background: var(--accent); color: var(--accent-ink); font-weight: 700; border-color: var(--accent);
  }
  .sheet footer button.primary:hover:not(:disabled) { background: #f7c169; }
  .sheet footer button.primary:disabled { opacity: 0.5; cursor: default; }
</style>
