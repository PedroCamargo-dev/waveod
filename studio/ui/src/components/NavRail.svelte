<script lang="ts">
  import mark from '../assets/mark.png';
  import Icon from './Icon.svelte';
  import { i18n, LANGUAGES, systemLang, t, type Choice, type MsgKey } from '../lib/i18n.svelte';
  import { studio, type Screen } from '../lib/store.svelte';
  import { reamp } from '../lib/reamp.svelte';
  import type { IconName } from '../lib/menus';

  type RailItem = { id: Screen; label: MsgKey; short: string; icon: IconName };

  const RIG_ITEMS: RailItem[] = [
    { id: 'grid', label: 'tab.grid', short: 'Cadeia', icon: 'grid' },
    { id: 'presets', label: 'tab.presets', short: 'Presets', icon: 'presets' },
  ];
  const LIB_ITEMS: RailItem[] = [
    { id: 'effects', label: 'tab.effects', short: 'Efeitos', icon: 'chip' },
    { id: 'nam', label: 'tab.nam', short: 'NAM', icon: 'nam' },
    { id: 'irs', label: 'tab.irs', short: 'IRs', icon: 'CAB' },
    { id: 'drums', label: 'tab.drums', short: 'Bateria', icon: 'drum' },
  ];
  const HW_ITEMS: RailItem[] = [
    { id: 'global', label: 'tab.global', short: 'Global', icon: 'sliders' },
    { id: 'perf', label: 'tab.perf', short: 'DSP', icon: 'tuner' },
    { id: 'pedal', label: 'tab.pedal', short: 'Pedal', icon: 'pedal' },
  ];

  const sysName = $derived(LANGUAGES.find((x) => x.code === systemLang())?.name ?? '');
  const shortLang = $derived(i18n.lang.split('-')[0].toUpperCase());
  const langName = $derived(LANGUAGES.find((x) => x.code === i18n.lang)?.name ?? '');

  const l = $derived(studio.link);
  const connected = $derived(l?.phase === 'connected');
  const tone = $derived(!l || l.phase === 'starting' || l.phase === 'searching' ? 'look' : connected ? 'ok' : 'bad');
  const statusTip = $derived(
    connected && l
      ? `${l.name} · v${l.version} · USB · P${l.protocol}`
      : !l ? t('link.initial') : l.phase,
  );
</script>

<aside class="rail" aria-label={t('top.screens')}>
  <div class="top-group">
    <button class="brand" onclick={() => studio.everConnected && studio.show('grid')} title="WaveOD Studio MOD v1.0">
      <img src={mark} alt="WaveOD" width="34" height="13" />
      <span class="ver">MOD 1.0</span>
    </button>

    <nav class="section">
      <span class="sec-lbl">RIG</span>
      {#each RIG_ITEMS as item (item.id)}
        <button class="nav-btn" class:current={studio.screen === item.id}
                disabled={!studio.everConnected}
                aria-current={studio.screen === item.id ? 'page' : undefined}
                title={t(item.label)}
                onclick={() => studio.show(item.id)}>
          <Icon name={item.icon} size={18} stroke={2} />
          <span>{item.short}</span>
        </button>
      {/each}
    </nav>

    <div class="sep"></div>

    <nav class="section">
      <span class="sec-lbl">LIB</span>
      {#each LIB_ITEMS as item (item.id)}
        <button class="nav-btn" class:current={studio.screen === item.id}
                disabled={!studio.everConnected}
                aria-current={studio.screen === item.id ? 'page' : undefined}
                title={t(item.label)}
                onclick={() => studio.show(item.id)}>
          <Icon name={item.icon} size={17} stroke={2} />
          <span>{item.short}</span>
        </button>
      {/each}
    </nav>
  </div>

  <div class="bottom-group">
    <div class="sep"></div>
    <nav class="section">
      <button class="nav-btn reamp-rail" class:current={reamp.open || reamp.playing}
              disabled={!studio.everConnected}
              title="Reamp — loop de áudio na cadeia via USB"
              onclick={() => reamp.toggle()}>
        <Icon name="play" size={16} stroke={2.1} />
        <span>Reamp</span>
      </button>
      {#each HW_ITEMS as item (item.id)}
        <button class="nav-btn" class:current={studio.screen === item.id}
                disabled={!studio.everConnected}
                aria-current={studio.screen === item.id ? 'page' : undefined}
                title={t(item.label)}
                onclick={() => studio.show(item.id)}>
          <Icon name={item.icon} size={17} stroke={2} />
          <span>{item.short}</span>
        </button>
      {/each}
    </nav>

    <div class="foot">
      <label class="lang" title="{t('lang.label')}: {langName}">
        <span>{shortLang}</span>
        <select value={i18n.choice} aria-label={t('lang.label')} onchange={(e) => i18n.set(e.currentTarget.value as Choice)}>
          <option value="system">{t('lang.system', { name: sysName })}</option>
          {#each LANGUAGES as x (x.code)}<option value={x.code}>{x.name}</option>{/each}
        </select>
      </label>

      <button class="usb-led" class:ok={tone === 'ok'} class:bad={tone === 'bad'} class:look={tone === 'look'}
              title={statusTip} onclick={() => studio.everConnected && studio.show('pedal')}>
        <span class="dot"></span>
        <span class="lbl">{connected ? 'USB' : tone === 'look' ? '···' : 'OFF'}</span>
      </button>
    </div>
  </div>
</aside>

<style>
  .rail {
    width: 64px;
    flex: none;
    display: flex;
    flex-direction: column;
    justify-content: space-between;
    align-items: center;
    padding: 10px 6px 10px;
    background: var(--rail-bg);
    border-right: 1px solid var(--line);
    box-shadow: inset -1px 0 0 rgba(255, 255, 255, 0.04);
    overflow-y: auto;
    scrollbar-width: none;
    z-index: 10;
  }
  .rail::-webkit-scrollbar { display: none; }

  .top-group, .bottom-group {
    width: 100%;
    display: flex;
    flex-direction: column;
    align-items: center;
    gap: 8px;
  }

  .brand {
    width: 50px;
    padding: 7px 4px 5px;
    border-radius: 10px;
    display: flex;
    flex-direction: column;
    align-items: center;
    gap: 4px;
    background: var(--brand-bg);
    border: 1px solid var(--brand-border);
    box-shadow: inset 0 1px 0 rgba(255, 255, 255, 0.09), 0 3px 8px rgba(0, 0, 0, 0.28);
  }
  .brand img { display: block; object-fit: contain; }
  .ver {
    font: 700 9px/1 var(--f-display);
    letter-spacing: 0.08em;
    color: var(--accent);
  }

  .section {
    width: 100%;
    display: flex;
    flex-direction: column;
    align-items: center;
    gap: 4px;
  }
  .sec-lbl {
    font: 700 9.5px/1 var(--f-display);
    letter-spacing: 0.14em;
    color: var(--dim);
    margin-bottom: 1px;
  }
  .sep {
    width: 34px;
    height: 1px;
    background: var(--line);
  }

  .nav-btn {
    position: relative;
    width: 50px;
    height: 44px;
    border-radius: 10px;
    display: flex;
    flex-direction: column;
    align-items: center;
    justify-content: center;
    gap: 3px;
    color: var(--label);
    border: 1px solid transparent;
    transition: background 0.14s, color 0.14s, border-color 0.14s, box-shadow 0.14s;
  }
  .nav-btn span {
    font: 600 10.5px/1 var(--f-display);
    letter-spacing: 0.03em;
    white-space: nowrap;
  }
  .nav-btn:hover:not(:disabled):not(.current) {
    color: var(--text);
    background: var(--raised);
    border-color: var(--border-off);
  }
  .nav-btn:disabled {
    color: var(--dim);
    opacity: 0.45;
    cursor: default;
  }
  .nav-btn.current {
    color: var(--accent);
    background: linear-gradient(180deg, color-mix(in srgb, var(--accent) 20%, transparent) 0%, color-mix(in srgb, var(--accent) 8%, transparent) 100%);
    border-color: color-mix(in srgb, var(--accent) 50%, transparent);
    box-shadow: inset 0 1px 0 rgba(255, 255, 255, 0.1), 0 0 12px color-mix(in srgb, var(--accent) 22%, transparent);
  }
  .nav-btn.current::before {
    content: '';
    position: absolute;
    left: -6px;
    top: 10px;
    bottom: 10px;
    width: 3px;
    border-radius: 0 3px 3px 0;
    background: var(--accent);
    box-shadow: 0 0 8px var(--accent);
  }

  .foot {
    width: 100%;
    display: flex;
    flex-direction: column;
    align-items: center;
    gap: 6px;
    padding-top: 4px;
  }
  .lang {
    position: relative;
    width: 44px;
    height: 24px;
    border-radius: 6px;
    display: grid;
    place-items: center;
    background: var(--bg);
    border: 1px solid var(--border-off);
    color: var(--label);
    font: 600 11px/1 var(--f-value);
    cursor: pointer;
  }
  .lang:hover { color: var(--text); border-color: var(--wire); }
  .lang select {
    position: absolute;
    inset: 0;
    opacity: 0;
    cursor: pointer;
  }

  .usb-led {
    width: 48px;
    padding: 5px 0;
    border-radius: 8px;
    display: flex;
    flex-direction: column;
    align-items: center;
    gap: 3px;
    background: var(--bg);
    border: 1px solid var(--line);
  }
  .usb-led:hover { border-color: var(--border-off); }
  .dot {
    width: 8px;
    height: 8px;
    border-radius: 50%;
    background: var(--dim);
  }
  .usb-led.ok .dot {
    background: var(--ok);
    box-shadow: 0 0 8px var(--ok);
  }
  .usb-led.bad .dot {
    background: var(--error);
    box-shadow: 0 0 8px var(--error);
  }
  .usb-led.look .dot {
    background: var(--amber);
    animation: blink 1.2s ease-in-out infinite;
  }
  .lbl {
    font: 700 9.5px/1 var(--f-value);
    color: var(--label);
  }
  .usb-led.ok .lbl { color: var(--ok); }
  .usb-led.bad .lbl { color: var(--error); }
  @keyframes blink { 50% { opacity: 0.25; } }
</style>
