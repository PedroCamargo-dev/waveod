<!--
  THESIS: the chain is the screen. The pedal's own 2 x 6 grid, wired the way the signal really flows, at a size
  you can grab; not a list of slots with a form beside it.
  OWN-WORLD: the QME-200 display grown up: near-black, amber for the app's own actions, every effect in its
  menu colour with the pedal's line icons; Barlow Semi Condensed names, Plex Mono readouts.
  STORY: open it, see the preset as the pedal plays it, pick a block, turn its knobs, drag models in, switch
  routing and scenes; the pedal answers every move.
  FIRST VIEWPORT: browser rail + list on the left (312px); preset bar on top of the stage; the grid centred
  and scaled to fit; the selected block's knobs in a 236px panel at the bottom.
  FORM: a grid of blocks with a side browser (user's choice), pedal identity (DESIGN.md).
-->
<script lang="ts">
  import TopBar from './components/TopBar.svelte';
  import StatusBar from './components/StatusBar.svelte';
  import Browser from './components/Browser.svelte';
  import PresetBar from './components/PresetBar.svelte';
  import Grid from './components/Grid.svelte';
  import ParamPanel from './components/ParamPanel.svelte';
  import Toast from './components/Toast.svelte';
  import Dialog from './components/Dialog.svelte';
  import PresetsScreen from './components/PresetsScreen.svelte';
  import DrumsScreen from './components/DrumsScreen.svelte';
  import ConnectScreen from './components/ConnectScreen.svelte';
  import PedalScreen from './components/PedalScreen.svelte';
  import EffectsScreen from './components/EffectsScreen.svelte';
  import NamScreen from './components/NamScreen.svelte';
  import GlobalScreen from './components/GlobalScreen.svelte';
  import IrsScreen from './components/IrsScreen.svelte';
  import PerfScreen from './components/PerfScreen.svelte';
  import FirmwareSheet from './components/FirmwareSheet.svelte';
  import PackImport from './components/PackImport.svelte';
  import ControlsEditor from './components/ControlsEditor.svelte';
  import ReampPanel from './components/ReampPanel.svelte';
  import LevelDialog from './components/LevelDialog.svelte';
  import { level } from './lib/level.svelte';
  import { reamp } from './lib/reamp.svelte';
  import { ctl } from './lib/ctl.svelte';
  import { pedal } from './lib/pedal.svelte';
  import { studio } from './lib/store.svelte';
  import { updates } from './lib/updates.svelte';
  import UpdateSheet from './components/UpdateSheet.svelte';
  import { untrack } from 'svelte';

  $effect(() => { void studio.start().then(() => updates.init()); });
  // a pedal connected (again, maybe with another firmware): the update sheet by itself when its firmware is older
  $effect(() => {
    void studio.link?.version;
    void studio.link?.phase;
    untrack(() => updates.popUp());
  });

  function key(e: KeyboardEvent) {
    const t = e.target as HTMLElement;
    if (t.tagName === 'INPUT' || studio.dialog || studio.progress || studio.pack || level.open || !studio.online) return;
    if (ctl.showsOn(studio.screen)) return;                  // the controls editor has its own keys
    // a dialog sheet (MicEditor, FirmwareSheet, PackImport, ReampPanel, ...) keeps the focus on its own div,
    // so none of the guards above see it: the grid's shortcuts belong to the screen underneath, not to it
    if (t.closest?.('[role="dialog"], [role="alertdialog"]')) return;
    // a modal that did not take the focus (the preset bar's discard confirm) still owns the keys
    if (document.querySelector('[aria-modal="true"]')) return;
    if ((e.ctrlKey || e.metaKey) && e.key.toLowerCase() === 's') {
      e.preventDefault();
      if (studio.rig?.dirty) void studio.save();
      return;
    }
    if (studio.screen !== 'grid') return;
    // Ctrl/Cmd + C / V: the block clipboard, only on the grid and never while a field is being edited
    const typing = t.tagName === 'TEXTAREA' || t.tagName === 'SELECT' || t.isContentEditable;
    if (!typing && (e.ctrlKey || e.metaKey) && !e.altKey && !e.shiftKey) {
      const k = e.key.toLowerCase();
      if (k === 'c' && studio.selectedBlock) {
        e.preventDefault();
        void studio.copyBlock();
        return;
      }
      if (k === 'v' && studio.blockClip) {
        e.preventDefault();
        void studio.pasteBlockLive();
        return;
      }
    }
    const blk = studio.selectedBlock;
    // Ctrl/Cmd + C / V: the block clipboard; not over a text being typed or selected, nor under a sheet or a question
    const k = e.key.toLowerCase();
    if ((e.ctrlKey || e.metaKey) && !e.altKey && !e.shiftKey && (k === 'c' || k === 'v') && studio.canClipboard) {
      const typing = t.tagName === 'TEXTAREA' || t.tagName === 'SELECT' || t.isContentEditable;
      const sheet = t.closest?.('[role="dialog"], [role="alertdialog"], [role="menu"]') ||
                    document.querySelector('[aria-modal="true"]');
      if (typing || sheet || (window.getSelection()?.toString() ?? '') !== '') return;
      if (k === 'c' && blk) {
        e.preventDefault();
        void studio.copyBlock(blk.slot);
      } else if (k === 'v' && studio.blockClip) {
        e.preventDefault();
        void studio.pasteBlock();
      }
      return;
    }
    if (e.key === 'Delete' && blk) void studio.remove(blk.slot);
    else if (e.key === 'Escape') studio.selection = null;
  }
</script>

<svelte:window onkeydown={key} />

<div class="app">
  <TopBar />
  <div class="body">
    {#if !studio.everConnected}
      <ConnectScreen />
    {:else if ctl.showsOn(studio.screen)}
      <ControlsEditor />
    {:else if studio.screen === 'presets'}
      <PresetsScreen />
    {:else if studio.screen === 'drums'}
      <DrumsScreen />
    {:else if studio.screen === 'pedal'}
      <PedalScreen />
    {:else if studio.screen === 'effects'}
      <EffectsScreen />
    {:else if studio.screen === 'nam'}
      <NamScreen />
    {:else if studio.screen === 'global'}
      <GlobalScreen />
    {:else if studio.screen === 'irs'}
      <IrsScreen />
    {:else if studio.screen === 'perf'}
      <PerfScreen />
    {:else}
      <Browser />
      <main>
        <PresetBar />
        <Grid />
        <ParamPanel />
      </main>
    {/if}
  </div>
  <StatusBar />
  {#if level.open}<LevelDialog />{/if}
  {#if reamp.open}<ReampPanel />{/if}
  {#if studio.everConnected && !studio.online && studio.link?.phase !== 'updating'}<ConnectScreen overlay />{/if}
  {#if updates.open && updates.release}<UpdateSheet />{/if}
  {#if pedal.fw}<FirmwareSheet />{/if}
  {#if studio.pack}<PackImport />{/if}
  <Toast />
  <Dialog />
</div>

<style>
  .app { display: flex; flex-direction: column; height: 100%; min-width: 1100px; }
  .body { flex: 1; display: flex; min-height: 0; }
  main { flex: 1; min-width: 0; display: flex; flex-direction: column; }
</style>
