import { defineConfig } from 'vite';
import fs from 'node:fs';
import path from 'node:path';
import { createSharedBanksPlugin } from '../ABDShared/Assets/banks/serveSharedBanksPlugin.js';

const sharedAssetsRoot = path.resolve(__dirname, '../ABDShared/Assets');
const sharedAssetsDir = path.resolve(sharedAssetsRoot, 'assets');
const bankManagerWorkspaceRoot = path.resolve(__dirname, '../ABDBankManager/packages/workspace/src');

function copyStaticAssetsPlugin() {
  return {
    name: 'abdrs760-copy-static',
    configureServer(server) {
      const wasmRoot = path.resolve(__dirname, 'WebUI/src/wasm');
      server.middlewares.use('/wasm', (req, res, next) => {
        const rel = decodeURIComponent((req.url || '/').split('?')[0]).replace(/^\/+/, '');
        const fp = path.resolve(wasmRoot, rel);
        if (!(fp === wasmRoot || fp.startsWith(wasmRoot + path.sep)) || !fs.existsSync(fp) || !fs.statSync(fp).isFile()) return next();
        res.setHeader('Content-Type', fp.endsWith('.wasm') ? 'application/wasm' : 'application/javascript; charset=utf-8');
        fs.createReadStream(fp).pipe(res);
      });
      const isInside = (fp, rootDir) => fp === rootDir || fp.startsWith(rootDir + path.sep);
      server.middlewares.use('/assets', (req, res, next) => {
        const rel = decodeURIComponent((req.url || '/').split('?')[0]).replace(/^\/+/, '');
        const pA = path.resolve(sharedAssetsDir, rel);
        const pB = path.resolve(sharedAssetsRoot, rel);
        const hit = (isInside(pA, sharedAssetsDir) && fs.existsSync(pA) && fs.statSync(pA).isFile())
          ? pA
          : ((isInside(pB, sharedAssetsRoot) && fs.existsSync(pB) && fs.statSync(pB).isFile()) ? pB : '');
        if (!hit) return next();
        const ext = path.extname(hit).toLowerCase();
        res.setHeader('Content-Type', ext === '.webp' ? 'image/webp' : ext === '.png' ? 'image/png' : ext === '.svg' ? 'image/svg+xml' : 'application/octet-stream');
        fs.createReadStream(hit).pipe(res);
      });
    },
    closeBundle() {
      const srcWasm = path.resolve(__dirname, 'WebUI/src/wasm');
      const dstWasm = path.resolve(__dirname, 'WebUI/dist/wasm');
      if (fs.existsSync(srcWasm)) {
        fs.mkdirSync(dstWasm, { recursive: true });
        for (const entry of fs.readdirSync(srcWasm)) {
          const fp = path.join(srcWasm, entry);
          if (fs.statSync(fp).isFile() && !entry.endsWith('_dsp.js')) fs.copyFileSync(fp, path.join(dstWasm, entry));
        }
      }
      const distDir = path.resolve(__dirname, 'WebUI/dist');
      const copyAsset = (rel) => {
        const pA = path.join(sharedAssetsDir, rel);
        const src = fs.existsSync(pA) ? pA : path.join(sharedAssetsRoot, rel);
        if (!fs.existsSync(src)) continue;
        const dst = path.join(distDir, 'assets', rel);
        fs.mkdirSync(path.dirname(dst), { recursive: true });
        fs.copyFileSync(src, dst);
      };
      for (const rel of ['bender.png', 'backgrounds/bg_tile512.webp', 'models/roland-s7xx.webp']) {
        copyAsset(rel);
      }
    },
  };
}

export default defineConfig({
  root: 'WebUI',
  base: './',
  resolve: {
    alias: { '@abdsynths/bank-manager-workspace': path.join(bankManagerWorkspaceRoot, 'index.js') },
  },
  plugins: [
    copyStaticAssetsPlugin(),
    createSharedBanksPlugin('roland-s7xx', path.resolve(__dirname, 'WebUI/dist')),
  ],
  build: { outDir: 'dist', emptyOutDir: true },
  server: { port: 5367, fs: { allow: [path.resolve(__dirname, '..')] } },
});
