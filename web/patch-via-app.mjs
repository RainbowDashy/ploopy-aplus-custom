import crypto from 'node:crypto';
import fs from 'node:fs';
import path from 'node:path';
import {createRequire} from 'node:module';

const viaAppDir = path.resolve(process.argv[2]);
const aplusJsonPath = path.resolve(process.argv[3]);
const baseUrl = (process.env.VITE_BASE_URL || '/').replace(/\/?$/, '/');
const routerBase = baseUrl.replace(/\/$/, '');

const require = createRequire(path.join(viaAppDir, 'package.json'));
const {keyboardDefinitionV3ToVIADefinitionV3, getTheme} = require('@the-via/reader');

// 1. Validate & compile via/aplus.json into public/definitions/v3/<vpid>.json
const rawDef = JSON.parse(fs.readFileSync(aplusJsonPath, 'utf8'));
const viaDef = keyboardDefinitionV3ToVIADefinitionV3(rawDef);
const vpid = viaDef.vendorProductId;

const defsDir = path.join(viaAppDir, 'public', 'definitions');
const v3Dir = path.join(defsDir, 'v3');
fs.mkdirSync(v3Dir, {recursive: true});

const viaDefStr = JSON.stringify(viaDef);
fs.writeFileSync(path.join(v3Dir, `${vpid}.json`), viaDefStr, 'utf8');

const supportedKbs = {
  generatedAt: Date.now(),
  version: '2.0.0',
  theme: getTheme(),
  vendorProductIds: {
    v2: [],
    v3: [vpid],
  },
};
fs.writeFileSync(
  path.join(defsDir, 'supported_kbs.json'),
  JSON.stringify(supportedKbs),
  'utf8',
);

const hash = crypto.createHash('sha256').update(viaDefStr).digest('hex');
fs.writeFileSync(path.join(defsDir, 'hash.json'), JSON.stringify(hash), 'utf8');
console.log(`Built VIA definition for ${viaDef.name} (vpid=${vpid}, hash=${hash.slice(0, 12)})`);

// 2. Patch vite.config.ts to support GitHub Pages subpath base
const viteConfigPath = path.join(viaAppDir, 'vite.config.ts');
let viteConfig = fs.readFileSync(viteConfigPath, 'utf8');
if (!viteConfig.includes('base:')) {
  viteConfig = viteConfig.replace(
    'export default defineConfig({',
    `export default defineConfig({\n  base: ${JSON.stringify(baseUrl)},`,
  );
  fs.writeFileSync(viteConfigPath, viteConfig, 'utf8');
}

// 3. Patch src/utils/device-store.ts to fetch definitions via BASE_URL and show slider input values
const deviceStorePath = path.join(viaAppDir, 'src', 'utils', 'device-store.ts');
let deviceStore = fs.readFileSync(deviceStorePath, 'utf8');
deviceStore = deviceStore
  .replace(
    "fetch('/definitions/supported_kbs.json'",
    'fetch(`${import.meta.env.BASE_URL}definitions/supported_kbs.json`',
  )
  .replace(
    'const url = `/definitions/${version}/${vpid}.json`;',
    'const url = `${import.meta.env.BASE_URL}definitions/${version}/${vpid}.json`;',
  )
  .replace(
    "ShowSliderValuesMode: 'Slider Only' as const,",
    "ShowSliderValuesMode: 'Slider & Input Field' as const,",
  );
fs.writeFileSync(deviceStorePath, deviceStore, 'utf8');

// 4. Patch src/containers/Root.tsx to wrap Routes in wouter <Router base={...}>
const rootPath = path.join(viaAppDir, 'src', 'containers', 'Root.tsx');
let rootTsx = fs.readFileSync(rootPath, 'utf8');
if (!rootTsx.includes('Router')) {
  rootTsx = `import {Router} from 'wouter';\n` + rootTsx;
  rootTsx = rootTsx.replace(
    '<Routes />',
    `<Router base={${JSON.stringify(routerBase)}}><Routes /></Router>`,
  );
  fs.writeFileSync(rootPath, rootTsx, 'utf8');
}

// 5. Patch index.html title and asset paths for subpath compatibility
const indexHtmlPath = path.join(viaAppDir, 'index.html');
let indexHtml = fs.readFileSync(indexHtmlPath, 'utf8');
indexHtml = indexHtml
  .replace('<title>VIA</title>', '<title>Ploopy A+ Trackball — VIA</title>')
  .replaceAll('href="/apple-touch-icon.png"', `href="${baseUrl}apple-touch-icon.png"`)
  .replaceAll('href="/favicon-32x32.png"', `href="${baseUrl}favicon-32x32.png"`)
  .replaceAll('href="/favicon-16x16.png"', `href="${baseUrl}favicon-16x16.png"`)
  .replaceAll('href="/site.webmanifest"', `href="${baseUrl}site.webmanifest"`)
  .replaceAll('href="/safari-pinned-tab.svg"', `href="${baseUrl}safari-pinned-tab.svg"`);
fs.writeFileSync(indexHtmlPath, indexHtml, 'utf8');

console.log(`Patched the-via/app cleanly for base=${baseUrl}`);
