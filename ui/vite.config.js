import { defineConfig } from "vite";

// Fixed output names so the C++ resource provider can serve index.html / index.js from BinaryData.
export default defineConfig({
  base: "./",
  build: {
    outDir: "dist",
    emptyOutDir: true,
    rollupOptions: {
      output: {
        entryFileNames: "index.js",
        chunkFileNames: "index.js",
        assetFileNames: "index.[ext]",
      },
    },
  },
});
