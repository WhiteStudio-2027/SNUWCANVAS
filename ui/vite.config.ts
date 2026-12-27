import { defineConfig } from 'vite';
import react from '@vitejs/plugin-react';

// The exe embeds these files as resources, so the names are fixed.
export default defineConfig({
  plugins: [react()],
  base: './',
  build: {
    outDir: '../.build/ui',
    emptyOutDir: true,
    modulePreload: { polyfill: false },
    chunkSizeWarningLimit: 1500,
    rollupOptions: { output: { entryFileNames: 'app.js', chunkFileNames: 'app-[name].js', assetFileNames: 'app.[ext]', inlineDynamicImports: true } },
  },
});
