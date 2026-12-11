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
      <li class:bad={!!p.error} style:--c={mi?.color ?? 'var(--error)'} style:--dark={mi?.dark ?? 'var(--error-bg)'}>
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
  .veil { position: fixed; inset: 0; z-index: 60; background: var(--veil); }
  .sheet {
    position: fixed; z-index: 61; left: 50%; top: 45%; transform: translate(-50%, -50%);
    width: min(620px, calc(100vw - 48px)); max-height: calc(100vh - 48px); overflow-y: auto;
    padding: 22px 22px 20px; border-radius: 16px; background: var(--deep); box-shadow: var(--float-shadow);
  }
  .sheet:focus { outline: none; }
  .sheet h3 { margin: 0 0 14px; font: 600 22px var(--f-display); }
  .sheet ul { list-style: none; margin: 0 0 14px; padding: 0; display: flex; flex-direction: column; gap: 6px; }
  .sheet li { display: flex; align-items: center; gap: 12px; padding: 8px 12px; border-radius: 12px; background: var(--surface); }
  .ic { width: 36px; height: 36px; display: grid; place-items: center; border-radius: 9px; background: var(--dark); color: var(--c); flex: none; }
  .txt { flex: 1; min-width: 0; display: flex; flex-direction: column; }
  .txt b { font: 600 16px var(--f-display); }
  .txt small { font-size: 13px; color: var(--second); white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
  .bad .txt small { color: var(--error); white-space: normal; }
  .state { font: 600 13px var(--f-display); color: var(--ok); white-space: nowrap; }
  .state.replace { color: var(--accent); }
  .hint { margin: 0 0 16px; font-size: 14px; color: var(--second); line-height: 1.45; }
  .sheet footer { display: flex; justify-content: flex-end; gap: 8px; }
  .sheet footer button {
    display: flex; align-items: center; gap: 7px; height: 36px; padding: 0 16px; border-radius: 18px;
    background: var(--raised); font: 600 15px/1 var(--f-display); transition: background 0.15s;
  }
  .sheet footer button:not(.primary):hover { background: var(--picked); }
  .sheet footer button.primary { background: var(--accent); color: var(--on-fill); }
  .sheet footer button.primary:hover:not(:disabled) { background: var(--accent-hover); }
  .sheet footer button.primary:disabled { opacity: 0.5; cursor: default; }
</style>
