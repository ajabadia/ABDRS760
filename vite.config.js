import { defineConfig } from 'vite';
import fs from 'node:fs';
import path from 'node:path';

const sharedAssetsRoot = path.resolve(__dirname, '../ABDShared/Assets');
const sharedAssetsDir = path.resolve(sharedAssetsRoot, 'assets');
const bankManagerWorkspaceRoot = path.resolve(__dirname, '../ABDBankManager/packages/workspace/src');

function copyStaticAssetsPlugin() {
  return {
    name: 'abdrs760-copy-static',
    configureServer(server) {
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
      const distDir = path.resolve(__dirname, 'WebUI/dist');
      for (const rel of ['bender.png', 'backgrounds/bg_tile512.webp', 'models/roland-s7xx.webp']) {
        const pA = path.join(sharedAssetsDir, rel);
        const src = fs.existsSync(pA) ? pA : path.join(sharedAssetsRoot, rel);
        if (!fs.existsSync(src)) continue;
        const dst = path.join(distDir, 'assets', rel);
        fs.mkdirSync(path.dirname(dst), { recursive: true });
        fs.copyFileSync(src, dst);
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
  plugins: [copyStaticAssetsPlugin()],
  build: { outDir: 'dist', emptyOutDir: true },
  server: { port: 5367, fs: { allow: [path.resolve(__dirname, '..')] } },
});
