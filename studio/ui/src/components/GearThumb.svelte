<script lang="ts">
  // 100% original miniature hardware representation for the signal chain (84x84).
  // Renders iconic, recognizable silhouettes per equipment motif: Boss rubber treadle, Tube Screamer
  // square switch, Klon Centaur cast gold + oxblood knobs, Fuzz Face round disc, Big Muff silkscreen,
  // Tape Echo twin reels, Marshall white piping + gold panel, Vox diamond weave, Mesa diamond-plate, etc.
  import { gearTheme } from '../lib/gear';
  import { menuInfo } from '../lib/menus';
  import type { Block } from '../lib/types';

  let { block, selected = false }: { block: Block; selected?: boolean } = $props();

  const theme = $derived(gearTheme(block.menu, block.name));
  const menu = $derived(menuInfo(block.menu));
  const isIr = $derived(block.menu === 6);
  const knobCount = $derived(Math.min(4, Math.max(1, theme.miniKnobs || 3)));
</script>

<div class="gear-thumb form-{theme.form} motif-{theme.motif} grille-{theme.grille} face-{theme.face} kstyle-{theme.knob}"
     class:on={block.on} class:off={!block.on} class:selected
     style:--top={theme.bodyTop} style:--bot={theme.bodyBot} style:--edge={theme.edge}
     style:--panel={theme.panelBg} style:--ink={theme.ink} style:--acc={theme.accent}
     style:--led={theme.led} style:--c={menu.color}>

  {#if theme.form === 'amp'}
    <div class="amp-handle"></div>
    <div class="amp-box">
      <span class="corner tl"></span><span class="corner tr"></span>
      <span class="corner bl"></span><span class="corner br"></span>
      {#if theme.motif === 'fender' || theme.motif === 'tweed'}
        <div class="amp-panel top-panel">
          <span class="jewel" class:lit={block.on}></span>
          <div class="amp-knobs">
            {#each [...Array(Math.min(5, knobCount)).keys()] as k (k)}
              <span class="mknob sm"></span>
            {/each}
          </div>
        </div>
        <div class="amp-grille">
          <span class="amp-logo angled">{menu.tag}</span>
        </div>
      {:else}
        <div class="amp-grille" class:diamond-plate={theme.face === 'diamond'}>
          <span class="amp-logo" class:script={theme.motif === 'marshall'}>{menu.tag}</span>
        </div>
        {#if theme.motif === 'marshall' || theme.motif === 'vox' || theme.motif === 'orange'}
          <span class="amp-piping"></span>
        {/if}
        <div class="amp-panel">
          <span class="jewel" class:lit={block.on}></span>
          <div class="amp-knobs">
            {#each [...Array(5).keys()] as k (k)}
              <span class="mknob sm"></span>
            {/each}
          </div>
        </div>
      {/if}
    </div>

  {:else if theme.form === 'cab'}
    <div class="cab-box">
      <span class="corner tl"></span><span class="corner tr"></span>
      <span class="corner bl"></span><span class="corner br"></span>
      <div class="cab-grille layout-{theme.cabLayout}">
        {#if theme.cabLayout === '4x12' || theme.cabLayout === '4x10'}
          {#each [0, 1, 2, 3] as s (s)}<span class="cone"><i></i></span>{/each}
        {:else if theme.cabLayout === '2x12' || theme.cabLayout === '2x10'}
          {#each [0, 1] as s (s)}<span class="cone"><i></i></span>{/each}
        {:else}
          <span class="cone big"><i></i></span>
        {/if}
      </div>
      <span class="cab-badge">{isIr ? 'IR' : theme.cabLayout}</span>
      <span class="mini-led cab-led" class:lit={block.on}></span>
    </div>

  {:else if theme.form === 'eq'}
    <div class="stomp-box eq-box">
      <span class="jack l"></span><span class="jack r"></span>
      <div class="eq-top">
        <span class="mini-led" class:lit={block.on}></span>
        <span class="stomp-tag">EQ</span>
      </div>
      <div class="eq-sliders">
        {#each [64, 38, 76, 54, 68] as h, i (i)}
          <span class="eq-slot"><i style:bottom="{h}%"></i></span>
        {/each}
      </div>
      {#if theme.motif === 'boss'}
        <div class="boss-pad"><span class="boss-ribs"></span></div>
      {:else}
        <div class="footswitch-pad"><span class="footswitch"></span></div>
      {/if}
    </div>

  {:else if theme.form === 'wah'}
    <div class="wah-box">
      <span class="jack l"></span><span class="jack r"></span>
      <div class="wah-treadle">
        <span class="wah-chrome-top"></span>
        <span class="wah-rib"></span>
        <span class="wah-rib"></span>
        <span class="wah-badge">{block.menu === 15 ? 'VOL' : 'WAH'}</span>
        <span class="wah-rib"></span>
        <span class="wah-rib"></span>
      </div>
      <span class="mini-led wah-led" class:lit={block.on}></span>
    </div>

  {:else if theme.form === 'nam'}
    <div class="nam-box">
      <span class="jack l"></span><span class="jack r"></span>
      <div class="nam-oled">
        <svg viewBox="0 0 60 22" class="nam-wave" aria-hidden="true">
          <path d="M2 11 L10 11 L15 4 L21 19 L27 3 L33 17 L38 7 L43 14 L48 11 L58 11" />
        </svg>
        <span class="nam-tag">NAM</span>
      </div>
      <div class="nam-row">
        <span class="mini-led" class:lit={block.on}></span>
        <span class="mknob"></span>
        <span class="mknob"></span>
        <span class="mknob"></span>
      </div>
    </div>

  {:else if theme.motif === 'fuzzface'}
    <!-- Iconic Circular Fuzz Face Enclosure -->
    <div class="fuzz-disc">
      <div class="fuzz-ring">
        <div class="fuzz-eyes">
          <span class="mknob"></span>
          <span class="mknob"></span>
        </div>
        <span class="mini-led" class:lit={block.on}></span>
        <span class="fuzz-smile"></span>
        <span class="footswitch"></span>
      </div>
    </div>

  {:else}
    <!-- Iconic Stompboxes (Boss, Tube Screamer, Klon Centaur, Big Muff, Plexi Gold, Tape, MXR, Boutique) -->
    <div class="stomp-box">
      <span class="jack l"></span><span class="jack r"></span>

      {#if theme.motif === 'boss'}
        <div class="boss-well">
          <div class="stomp-knobs count-{knobCount}">
            {#each [...Array(knobCount).keys()] as k (k)}
              <span class="mknob"></span>
            {/each}
          </div>
        </div>
        <div class="boss-neck">
          <span class="mini-led" class:lit={block.on}></span>
          <span class="stomp-tag">{menu.tag}</span>
        </div>
        <div class="boss-pad">
          <span class="boss-ribs"></span>
        </div>

      {:else if theme.motif === 'screamer'}
        <div class="ts-well">
          <div class="stomp-knobs count-3">
            <span class="mknob"></span>
            <span class="mknob sm"></span>
            <span class="mknob"></span>
          </div>
          <span class="mini-led" class:lit={block.on}></span>
        </div>
        <div class="ts-switch">
          <span class="ts-actuator"></span>
        </div>

      {:else if theme.motif === 'centaur'}
        <div class="klon-ears"></div>
        <div class="stomp-head">
          <div class="stomp-knobs count-3">
            <span class="mknob"></span>
            <span class="mknob"></span>
            <span class="mknob"></span>
          </div>
          <span class="mini-led" class:lit={block.on}></span>
        </div>
        <svg viewBox="0 0 44 16" class="klon-art" aria-hidden="true">
          <path d="M8 14 L15 7 L22 9 L28 3 L35 8 M24 6 L34 4 M14 14 L18 9 L26 14" />
        </svg>
        <span class="footswitch"></span>

      {:else if theme.motif === 'tape'}
        <div class="tape-window">
          <span class="reel"></span>
          <span class="reel"></span>
          <span class="mini-led" class:lit={block.on}></span>
        </div>
        <div class="stomp-knobs count-{Math.min(3, knobCount)}">
          {#each [...Array(Math.min(3, knobCount)).keys()] as k (k)}
            <span class="mknob sm"></span>
          {/each}
        </div>
        <span class="footswitch"></span>

      {:else}
        <div class="stomp-head">
          <div class="stomp-knobs count-{knobCount}">
            {#each [...Array(knobCount).keys()] as k (k)}
              <span class="mknob" class:big={knobCount === 1}></span>
            {/each}
          </div>
          <span class="mini-led" class:lit={block.on}></span>
        </div>
        <div class="stomp-plate" class:muff-frame={theme.motif === 'muff'} class:gold-frame={theme.motif === 'plexi-pedal'}>
          <span class="stomp-tag">{menu.tag}</span>
        </div>
        <div class="footswitch-pad">
          <span class="footswitch"></span>
        </div>
      {/if}
    </div>
  {/if}
</div>

<style>
  .gear-thumb {
    position: absolute;
    inset: 0;
    display: grid;
    place-items: center;
    pointer-events: none;
    transition: transform 0.15s var(--ease-out), filter 0.2s;
  }
  .gear-thumb.off {
    filter: saturate(0.32) brightness(0.66);
  }
  .gear-thumb.selected {
    filter: drop-shadow(0 0 10px color-mix(in srgb, var(--c) 62%, transparent));
  }
  .gear-thumb.off.selected {
    filter: saturate(0.48) brightness(0.84) drop-shadow(0 0 7px rgba(255, 255, 255, 0.25));
  }

  /* Side P10 jacks */
  .jack {
    position: absolute;
    top: 26px;
    width: 4px;
    height: 11px;
    border-radius: 1px;
    background: linear-gradient(180deg, #e2e8f0, #64748b);
    border: 1px solid #1e293b;
  }
  .jack.l { left: -4px; }
  .jack.r { right: -4px; }

  /* Corner protectors */
  .corner {
    position: absolute;
    width: 7px;
    height: 7px;
    background: linear-gradient(135deg, #727782, #1f2126);
    border: 1px solid #0f1012;
    z-index: 2;
  }
  .corner.tl { top: -1px; left: -1px; border-radius: 5px 0 3px 0; }
  .corner.tr { top: -1px; right: -1px; border-radius: 0 5px 0 3px; }
  .corner.bl { bottom: -1px; left: -1px; border-radius: 0 3px 0 5px; }
  .corner.br { bottom: -1px; right: -1px; border-radius: 3px 0 5px 0; }

  /* Micro knobs styled per hardware family */
  .mknob {
    width: 11px;
    height: 11px;
    border-radius: 50%;
    background: radial-gradient(circle at 35% 30%, #525660, #141519 76%);
    border: 1px solid rgba(255, 255, 255, 0.26);
    box-shadow: 0 2px 3px rgba(0, 0, 0, 0.7);
    position: relative;
  }
  .mknob.big { width: 17px; height: 17px; }
  .mknob::after {
    content: '';
    position: absolute;
    top: 1.5px;
    left: 50%;
    width: 1.5px;
    height: 4px;
    background: #f8fafc;
    transform: translateX(-50%);
    border-radius: 1px;
  }
  .mknob.big::after { height: 6px; width: 2px; top: 2px; }
  .mknob.sm { width: 8px; height: 8px; }
  .mknob.sm::after { height: 3px; top: 1px; }

  .kstyle-marshall .mknob {
    background: radial-gradient(circle at 35% 30%, #f5dc8e 0 52%, #18181b 56% 100%);
    border-color: #27272a;
  }
  .kstyle-marshall .mknob::after { background: #181305; }
  .kstyle-oxblood .mknob {
    background: radial-gradient(circle at 35% 30%, #8c2620, #420e0b 80%);
    border-color: rgba(255, 235, 200, 0.35);
  }
  .kstyle-cream .mknob, .kstyle-chicken .mknob {
    background: radial-gradient(circle at 35% 30%, #fffbeb, #ccbda0 80%);
    border-color: #786c54;
  }
  .kstyle-cream .mknob::after, .kstyle-chicken .mknob::after { background: #1c1917; }
  .kstyle-chrome .mknob, .kstyle-boss .mknob {
    background: radial-gradient(circle at 35% 30%, #ffffff 0 46%, #333842 52% 100%);
  }
  .kstyle-chrome .mknob::after, .kstyle-boss .mknob::after { background: #0f172a; }

  .mini-led {
    width: 7px;
    height: 7px;
    border-radius: 50%;
    background: #2b1616;
    border: 1px solid rgba(0, 0, 0, 0.78);
    box-shadow: inset 0 1px 1px rgba(255, 255, 255, 0.25);
    flex: none;
  }
  .mini-led.lit {
    background: radial-gradient(circle at 35% 35%, #ffffff, var(--led) 55%);
    box-shadow: 0 0 9px var(--led), 0 0 3px #fff;
  }

  /* ---- AMP HEAD ---- */
  .amp-handle {
    position: absolute;
    top: 8px;
    width: 32px;
    height: 5px;
    border-radius: 4px 4px 0 0;
    background: linear-gradient(180deg, #423f3b, #171615);
    border: 1px solid #5c5852;
    border-bottom: 0;
  }
  .amp-box {
    position: relative;
    width: 82px;
    height: 60px;
    margin-top: 6px;
    border-radius: 6px;
    background: linear-gradient(180deg, var(--top), var(--bot));
    border: 2px solid var(--edge);
    box-shadow: 0 7px 15px rgba(0, 0, 0, 0.72), inset 0 1px 0 rgba(255, 255, 255, 0.2);
    display: flex;
    flex-direction: column;
    padding: 4px;
    gap: 2px;
    overflow: hidden;
  }
  .gear-thumb.selected .amp-box {
    border-color: var(--c);
    box-shadow: 0 0 0 2px var(--c), 0 7px 16px rgba(0, 0, 0, 0.75);
  }
  .amp-piping {
    height: 1.5px;
    background: linear-gradient(90deg, rgba(255,255,255,0.45), #fff9eb, rgba(255,255,255,0.45));
    border-radius: 1px;
    flex: none;
  }
  .motif-vox .amp-piping {
    background: linear-gradient(90deg, #b8893d, #f5d386, #b8893d);
  }
  .amp-grille {
    flex: 1;
    border-radius: 3px;
    border: 1px solid rgba(255, 255, 255, 0.14);
    display: grid;
    place-items: center;
    background-color: #141312;
    background-image:
      repeating-linear-gradient(45deg, rgba(255,255,255,0.06) 0 1px, transparent 1px 3px),
      repeating-linear-gradient(-45deg, rgba(255,255,255,0.06) 0 1px, transparent 1px 3px);
  }
  .amp-grille.diamond-plate {
    background-color: #3a3f4a;
    background-image:
      linear-gradient(135deg, rgba(255,255,255,0.28) 25%, transparent 25%),
      linear-gradient(225deg, rgba(255,255,255,0.22) 25%, transparent 25%),
      linear-gradient(180deg, #525968 0%, #252932 100%);
    background-size: 6px 6px, 6px 6px, 100% 100%;
  }
  .grille-wheat .amp-grille, .grille-wheat .cab-grille {
    background-color: #54452b;
    background-image:
      repeating-linear-gradient(0deg, rgba(255,235,190,0.2) 0 1px, transparent 1px 3px),
      repeating-linear-gradient(90deg, rgba(255,235,190,0.15) 0 1px, transparent 1px 3px);
  }
  .grille-salt .amp-grille, .grille-salt .cab-grille {
    background-color: #292723;
    background-image:
      repeating-linear-gradient(45deg, rgba(235,230,220,0.18) 0 1px, transparent 1px 3px),
      repeating-linear-gradient(-45deg, rgba(20,18,16,0.38) 0 1px, transparent 1px 3px);
  }
  .grille-vox .amp-grille, .grille-vox .cab-grille {
    background-color: #42251d;
    background-image:
      repeating-linear-gradient(60deg, rgba(235,186,104,0.34) 0 1px, transparent 1px 6px),
      repeating-linear-gradient(-60deg, rgba(235,186,104,0.34) 0 1px, transparent 1px 6px);
  }
  .grille-silver .amp-grille, .grille-silver .cab-grille {
    background-color: #454d59;
    background-image:
      repeating-linear-gradient(0deg, rgba(224,242,254,0.26) 0 1px, transparent 1px 3px),
      repeating-linear-gradient(90deg, rgba(255,255,255,0.2) 0 1px, transparent 1px 3px);
  }
  .grille-oxblood .amp-grille, .grille-oxblood .cab-grille {
    background-color: #52201a;
    background-image:
      repeating-linear-gradient(0deg, rgba(245,196,120,0.24) 0 1px, transparent 1px 4px),
      repeating-linear-gradient(90deg, rgba(0,0,0,0.25) 0 1px, transparent 1px 3px);
  }
  .amp-logo {
    font: 700 8px/1 var(--f-display);
    letter-spacing: 0.14em;
    color: #fff8eb;
    padding: 1.5px 5px;
    border-radius: 2px;
    background: rgba(8, 8, 8, 0.72);
    border: 1px solid rgba(255, 255, 255, 0.25);
  }
  .amp-logo.script {
    background: transparent;
    border: 0;
    color: #fff6dc;
    font: italic 800 10px/1 Georgia, serif;
    letter-spacing: 0.04em;
    text-shadow: 0 1px 3px rgba(0, 0, 0, 0.9);
  }
  .amp-logo.angled {
    justify-self: start;
    align-self: start;
    margin: 3px 0 0 4px;
    transform: rotate(-8deg);
  }
  .amp-panel {
    height: 17px;
    border-radius: 2px;
    background: var(--panel);
    display: flex;
    align-items: center;
    justify-content: space-between;
    padding: 0 5px;
    box-shadow: inset 0 1px 0 rgba(255, 255, 255, 0.35);
  }
  .jewel {
    width: 6.5px;
    height: 6.5px;
    border-radius: 50%;
    background: #3d1212;
    border: 1px solid rgba(0, 0, 0, 0.65);
    flex: none;
  }
  .jewel.lit {
    background: radial-gradient(circle at 35% 35%, #ffffff, var(--led) 55%);
    box-shadow: 0 0 9px var(--led);
  }
  .amp-knobs { display: flex; align-items: center; gap: 2.5px; }

  /* ---- SPEAKER CABINET / IR ---- */
  .cab-box {
    position: relative;
    width: 78px;
    height: 76px;
    border-radius: 7px;
    background: linear-gradient(180deg, var(--top), var(--bot));
    border: 2px solid var(--edge);
    box-shadow: 0 7px 15px rgba(0, 0, 0, 0.7);
    padding: 5px;
    display: grid;
  }
  .gear-thumb.selected .cab-box {
    border-color: var(--c);
    box-shadow: 0 0 0 2px var(--c), 0 7px 16px rgba(0, 0, 0, 0.75);
  }
  .cab-grille {
    border-radius: 4px;
    border: 1px solid rgba(255, 255, 255, 0.22);
    background-color: #181715;
    display: grid;
    place-items: center;
    padding: 4px;
    gap: 3px;
  }
  .cab-grille.layout-4x12, .cab-grille.layout-4x10 { grid-template-columns: 1fr 1fr; grid-template-rows: 1fr 1fr; }
  .cab-grille.layout-2x12, .cab-grille.layout-2x10 { grid-template-columns: 1fr 1fr; }
  .cone {
    width: 25px;
    height: 25px;
    border-radius: 50%;
    background: radial-gradient(circle, #0d0d0d 0 24%, #2d2b28 28% 60%, #121110 68% 100%);
    border: 1px solid rgba(255, 255, 255, 0.12);
    display: grid;
    place-items: center;
  }
  .cone i {
    width: 7px;
    height: 7px;
    border-radius: 50%;
    background: radial-gradient(circle at 35% 35%, #5c5852, #1a1917);
  }
  .cone.big { width: 48px; height: 48px; }
  .cone.big i { width: 14px; height: 14px; }
  .cab-badge {
    position: absolute;
    top: 7px;
    left: 50%;
    transform: translateX(-50%);
    font: 700 8px/1 var(--f-value);
    letter-spacing: 0.06em;
    color: #fff6e0;
    background: rgba(0, 0, 0, 0.78);
    border: 1px solid rgba(255, 255, 255, 0.25);
    padding: 1.5px 4.5px;
    border-radius: 2px;
  }
  .cab-led { position: absolute; bottom: 8px; right: 8px; }

  /* ---- CIRCULAR FUZZ FACE ---- */
  .fuzz-disc {
    width: 74px;
    height: 74px;
    border-radius: 50%;
    background: radial-gradient(circle at 35% 28%, var(--top), var(--bot) 78%);
    border: 2.5px solid var(--edge);
    box-shadow: 0 7px 15px rgba(0, 0, 0, 0.72), inset 0 2px 4px rgba(255, 255, 255, 0.32);
    display: grid;
    place-items: center;
    padding: 5px;
  }
  .gear-thumb.selected .fuzz-disc {
    border-color: #ffffff;
    box-shadow: 0 0 0 2px var(--c), 0 7px 16px rgba(0, 0, 0, 0.75);
  }
  .fuzz-ring {
    width: 100%;
    height: 100%;
    border-radius: 50%;
    border: 1.5px solid rgba(255, 255, 255, 0.35);
    display: flex;
    flex-direction: column;
    align-items: center;
    justify-content: space-between;
    padding: 7px 6px 5px;
  }
  .fuzz-eyes { display: flex; gap: 11px; }
  .fuzz-smile {
    width: 30px;
    height: 6px;
    border-bottom: 2.5px solid rgba(255, 255, 255, 0.85);
    border-radius: 0 0 20px 20px;
    margin-top: -3px;
  }

  /* ---- STOMPBOX ---- */
  .stomp-box {
    position: relative;
    width: 64px;
    height: 82px;
    border-radius: 9px;
    background: linear-gradient(170deg, var(--top) 0%, var(--bot) 100%);
    border: 2px solid var(--edge);
    box-shadow: 0 7px 15px rgba(0, 0, 0, 0.7), inset 0 1px 0 rgba(255, 255, 255, 0.38), inset 0 -2px 4px rgba(0, 0, 0, 0.38);
    display: flex;
    flex-direction: column;
    align-items: center;
    justify-content: space-between;
    padding: 5px 5px 5px;
  }
  .motif-centaur .stomp-box {
    width: 72px;
    border-radius: 13px 13px 8px 8px;
  }
  .klon-ears {
    position: absolute;
    top: -3px;
    width: 38px;
    height: 5px;
    border-radius: 6px 6px 0 0;
    background: var(--top);
    border: 1.5px solid var(--edge);
    border-bottom: 0;
  }
  .klon-art {
    width: 40px;
    height: 14px;
    fill: none;
    stroke: var(--acc);
    stroke-width: 1.5;
    stroke-linecap: round;
    stroke-linejoin: round;
    opacity: 0.85;
  }
  .gear-thumb.selected .stomp-box {
    border-color: #ffffff;
    box-shadow: 0 0 0 2px var(--c), 0 7px 16px rgba(0, 0, 0, 0.78);
  }

  /* Boss Compact Silhouette */
  .boss-well {
    width: 100%;
    padding: 4px 3px;
    border-radius: 5px;
    background: rgba(0, 0, 0, 0.28);
    box-shadow: inset 0 1px 3px rgba(0, 0, 0, 0.55);
    display: grid;
    place-items: center;
  }
  .boss-neck {
    width: 100%;
    display: flex;
    align-items: center;
    justify-content: space-between;
    padding: 0 3px;
  }
  .boss-pad {
    width: 100%;
    height: 30px;
    border-radius: 5px;
    background: linear-gradient(180deg, #27292e 0%, #121316 100%);
    border: 1.5px solid #3f434d;
    padding: 4px;
    display: flex;
    align-items: center;
  }
  .boss-ribs {
    width: 100%;
    height: 100%;
    border-radius: 2px;
    background: repeating-linear-gradient(180deg, #1b1d21 0 2px, #0d0e11 2px 4px);
  }

  /* Tube Screamer Silhouette */
  .ts-well {
    width: 100%;
    padding: 4px 3px 3px;
    border-radius: 5px;
    background: rgba(0, 0, 0, 0.24);
    border: 1px solid rgba(255, 255, 255, 0.18);
    display: flex;
    flex-direction: column;
    align-items: center;
    gap: 3px;
  }
  .ts-switch {
    width: 44px;
    height: 29px;
    border-radius: 4px;
    background: linear-gradient(180deg, #d1d5db, #6b7280);
    padding: 2.5px;
    box-shadow: 0 2px 4px rgba(0, 0, 0, 0.6);
  }
  .ts-actuator {
    display: block;
    width: 100%;
    height: 100%;
    border-radius: 2px;
    background: repeating-linear-gradient(180deg, #24262b 0 2px, #141619 2px 4px);
  }

  /* Tape Echo Twin Reels */
  .tape-window {
    width: 100%;
    height: 20px;
    border-radius: 4px;
    background: #0d120f;
    border: 1px solid rgba(255, 255, 255, 0.2);
    display: flex;
    align-items: center;
    justify-content: space-evenly;
    padding: 0 3px;
  }
  .reel {
    width: 12px;
    height: 12px;
    border-radius: 50%;
    background: radial-gradient(circle, #1f2421 0 25%, #cbd5e1 28% 58%, #334155 62% 100%);
  }

  .stomp-head {
    width: 100%;
    display: flex;
    flex-direction: column;
    align-items: center;
    gap: 4px;
  }
  .stomp-knobs {
    display: flex;
    align-items: center;
    justify-content: center;
    gap: 4px;
    flex-wrap: wrap;
  }
  .stomp-knobs.count-4 {
    display: grid;
    grid-template-columns: 1fr 1fr;
    gap: 3px 7px;
  }
  .stomp-plate {
    width: 100%;
    display: flex;
    justify-content: center;
    padding: 1px 3px;
    border-radius: 3px;
  }
  .stomp-plate.muff-frame {
    border: 1.5px solid var(--acc);
    background: rgba(0, 0, 0, 0.14);
  }
  .stomp-plate.gold-frame {
    border: 1px solid #d4af37;
    background: rgba(212, 175, 55, 0.1);
  }
  .stomp-tag {
    font: 700 8px/1 var(--f-display);
    letter-spacing: 0.1em;
    color: var(--ink);
    opacity: 0.94;
  }
  .footswitch-pad {
    width: 44px;
    height: 21px;
    border-radius: 5px;
    background: linear-gradient(180deg, rgba(0, 0, 0, 0.36), rgba(0, 0, 0, 0.64));
    border: 1px solid rgba(255, 255, 255, 0.18);
    display: grid;
    place-items: center;
  }
  .footswitch {
    width: 14px;
    height: 14px;
    border-radius: 50%;
    background: radial-gradient(circle at 35% 30%, #f8fafc, #94a3b8 55%, #475569 100%);
    border: 2px solid #1e293b;
    box-shadow: 0 2px 3px rgba(0, 0, 0, 0.7);
  }

  /* ---- GRAPHIC EQ ---- */
  .eq-box { width: 70px; padding: 5px; }
  .eq-top { width: 100%; display: flex; align-items: center; justify-content: space-between; padding: 0 3px; }
  .eq-sliders {
    width: 100%;
    height: 30px;
    display: flex;
    align-items: center;
    justify-content: space-around;
    padding: 0 2px;
  }
  .eq-slot { position: relative; width: 3px; height: 24px; border-radius: 2px; background: #0a0c0a; }
  .eq-slot i {
    position: absolute;
    left: 50%;
    transform: translate(-50%, 50%);
    width: 8px;
    height: 4px;
    border-radius: 1px;
    background: var(--acc);
    box-shadow: 0 1px 2px rgba(0, 0, 0, 0.8);
  }

  /* ---- WAH / VOLUME ROCKER ---- */
  .wah-box {
    position: relative;
    width: 54px;
    height: 84px;
    border-radius: 13px 13px 9px 9px;
    background: linear-gradient(180deg, var(--top), var(--bot));
    border: 2px solid var(--edge);
    box-shadow: 0 7px 15px rgba(0, 0, 0, 0.72);
    padding: 4px;
    display: flex;
    flex-direction: column;
    align-items: center;
    justify-content: center;
  }
  .gear-thumb.selected .wah-box {
    border-color: var(--c);
    box-shadow: 0 0 0 2px var(--c), 0 7px 16px rgba(0, 0, 0, 0.78);
  }
  .wah-treadle {
    width: 100%;
    height: 100%;
    border-radius: 9px 9px 6px 6px;
    background: linear-gradient(180deg, #24252a 0%, #111216 100%);
    border: 1px solid rgba(255, 255, 255, 0.18);
    display: flex;
    flex-direction: column;
    align-items: center;
    justify-content: space-evenly;
    padding: 4px 5px;
    overflow: hidden;
  }
  .wah-chrome-top {
    width: 84%;
    height: 4px;
    border-radius: 3px;
    background: linear-gradient(90deg, #94a3b8, #f8fafc, #64748b);
  }
  .wah-rib {
    width: 100%;
    height: 3px;
    border-radius: 2px;
    background: #33353d;
    box-shadow: inset 0 1px 0 rgba(255, 255, 255, 0.12);
  }
  .wah-badge {
    font: 700 8.5px/1 var(--f-display);
    letter-spacing: 0.12em;
    color: var(--acc);
  }
  .wah-led { position: absolute; top: 4px; right: 4px; }

  /* ---- NAM / CLONE NEURAL MODULE ---- */
  .nam-box {
    position: relative;
    width: 80px;
    height: 68px;
    border-radius: 9px;
    background: linear-gradient(160deg, #2b2d34 0%, #14151a 100%);
    border: 2px solid var(--edge);
    box-shadow: 0 7px 15px rgba(0, 0, 0, 0.72), inset 0 1px 0 rgba(255, 255, 255, 0.2);
    padding: 6px;
    display: flex;
    flex-direction: column;
    justify-content: space-between;
  }
  .gear-thumb.selected .nam-box {
    border-color: var(--c);
    box-shadow: 0 0 0 2px var(--c), 0 7px 16px rgba(0, 0, 0, 0.78);
  }
  .nam-oled {
    position: relative;
    height: 30px;
    border-radius: 4px;
    background: #0a0908;
    border: 1px solid #523b20;
    box-shadow: inset 0 0 10px rgba(242, 175, 72, 0.16);
    display: grid;
    place-items: center;
    overflow: hidden;
  }
  .nam-wave {
    width: 100%;
    height: 22px;
    fill: none;
    stroke: var(--acc);
    stroke-width: 1.8;
    stroke-linecap: round;
    stroke-linejoin: round;
    filter: drop-shadow(0 0 3px var(--acc));
  }
  .nam-tag { position: absolute; top: 2px; right: 3px; font: 700 7px/1 var(--f-value); color: var(--acc); }
  .nam-row { display: flex; align-items: center; justify-content: space-between; padding: 0 2px; }
</style>
