import { defineConfig } from 'vite';
import { svelte } from '@sveltejs/vite-plugin-svelte';

// The build goes into the Python package, which serves it in the pywebview window (fwports/fwports/app.py). The
// look is waveod Studio's: its tokens and fonts (studio/ui/src/app.css) come in from there.
export default defineConfig({
  plugins: [svelte()],
  base: './',
  build: {
    outDir: '../fwports/web',
    emptyOutDir: true,
    target: 'es2022',
  },
  server: { port: 5174, strictPort: true, fs: { allow: ['..', '../../studio/ui'] } },
});
