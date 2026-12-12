import { defineConfig } from "vite";
import react from "@vitejs/plugin-react";

// sp-type-gui 前端（React + assistant-ui）
// Tailwind v4 走 PostCSS（postcss.config.mjs），规避 @tailwindcss/vite 的 exports 解析问题
// dev 模式下 /api 代理到 C++ 后端（127.0.0.1:18081），与 web_index.hpp 的接口完全一致
export default defineConfig({
  plugins: [react()],
  resolve: {
    preserveSymlinks: true,
  },
  server: {
    port: 5170,
    proxy: {
      "/api": {
        target: "http://127.0.0.1:18081",
        changeOrigin: true,
      },
    },
  },
});
