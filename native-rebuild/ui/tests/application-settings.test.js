import test from 'node:test';
import assert from 'node:assert/strict';
import {existsSync,readFileSync} from 'node:fs';
import {spawnSync} from 'node:child_process';
import {fileURLToPath} from 'node:url';
import {homedir} from 'node:os';
import path from 'node:path';
const moduleUrl=new URL('../application-settings.js',import.meta.url);
test('独立设置模块验证固定快照，不接受旧更新协议或凭据',async()=>{
  assert.ok(existsSync(moduleUrl),'需要独立 application-settings.js');
  const {mountApplicationSettings,isApplicationSettingsSnapshot}=await import(moduleUrl);
  assert.equal(typeof mountApplicationSettings,'function');
  const message={version:1,type:'app-settings-state',revision:1,language:'zh-CN',uiTheme:'dark-violet',performanceSettings:{fullscreenBehavior:'pause',focusBehavior:'ignore',batteryBehavior:'ignore',powerSaverBehavior:'ignore',remoteDesktopBehavior:'pause',restartAfterLockScreen:false,displayPausePolicy:'per-display',algorithm:'grid'},autostart:false,
    busy:false,error:'',update:{status:'idle',version:'',progress:0}};
  assert.equal(isApplicationSettingsSnapshot(message),true);
  assert.equal(isApplicationSettingsSnapshot({...message,updateReminders:true}),true);
  assert.equal(isApplicationSettingsSnapshot({...message,updateReminders:false,interfaceScale:70}),true);
  assert.equal(isApplicationSettingsSnapshot({...message,updateReminders:'yes'}),false);
  for(const fields of [{language:'fr'},{uiTheme:'bright-red'},
    {performanceSettings:{...message.performanceSettings,algorithm:'unknown'}},{autostart:null},{busy:'true'},{revision:-1},
    {revision:Infinity},{error:'<script>'},{token:'secret'},{update:{status:'latest',version:'',progress:0}},
    {update:{status:'available',version:'2',progress:101}}])
    assert.equal(isApplicationSettingsSnapshot({...message,...fields}),false,JSON.stringify(fields));
  const css=readFileSync(new URL('../application-settings.css',import.meta.url),'utf8');
  const shared=readFileSync(new URL('../settings-frame.css',import.meta.url),'utf8');
  assert.match(shared,/\.settings--sidebar, \.application-settings\s*\{/);
  assert.doesNotMatch(css,/grid-template-columns:\s*(?:220|190)px/,'application settings reuse the shared responsive sidebar');
  assert.match(css,/width:\s*88px/);
  assert.equal(isApplicationSettingsSnapshot({...message,uiTheme:'light-blue'}),true,'旧云白快照的其他设置仍可读取');
  assert.match(await readFileSync(new URL('../application-settings.js',import.meta.url),'utf8'),/data-setting="autostart"/);
  assert.doesNotMatch(await readFileSync(new URL('../application-settings.js',import.meta.url),'utf8'),/data-support-note/);
});
test('设置 DOM 的 pending、语言、返回与更新兼容性回归',t=>{
  const jsdom=process.env.LUME_JSDOM_PATH || process.env.LUME_JSDOM;
  if(!jsdom) return t.skip('设置 LUME_JSDOM_PATH 为已有 jsdom/lib/api.js 绝对路径后运行 DOM 回归');
  assert.ok(existsSync(moduleUrl),'需要独立 application-settings.js');
  const result=spawnSync(process.execPath,[fileURLToPath(new URL('./application-settings-dom.mjs',import.meta.url)),jsdom],{encoding:'utf8'});
  assert.equal(result.status,0,result.stdout+result.stderr);
  t.diagnostic(result.stdout.trim());
});
test('真实浏览器验证标题栏鼠标退出、头像回退及五种尺寸设置页面',{
  skip:process.env.LUME_UI_BROWSER_TESTS!=='1',
},()=>{
  const playwright=process.env.LUME_PLAYWRIGHT_DIR ||
    path.join(homedir(),'.cache/codex-runtimes/codex-primary-runtime/dependencies/node/node_modules/playwright');
  const output=fileURLToPath(new URL('../../../build-artifacts/native-rebuild/application-settings-browser/',import.meta.url));
  const result=spawnSync(process.execPath,[
    fileURLToPath(new URL('./application-settings-browser.mjs',import.meta.url)),playwright,output,
  ],{encoding:'utf8',timeout:120000});
  assert.equal(result.status,0,result.stdout+result.stderr);
});

test('便携预览版从主窗口打开关于和问题反馈', {
  skip:process.env.LUME_UI_BROWSER_TESTS!=='1',timeout:30000,
},async()=>{
  const {createBrowserHarness}=await import('./component-settings-browser.mjs');
  const harness=await createBrowserHarness(fileURLToPath(new URL('../../../build-artifacts/native-rebuild/browser/brand/',import.meta.url)));
  try {
    const page=await harness.browser.newPage({viewport:{width:800,height:600},reducedMotion:'reduce'});
    page.setDefaultTimeout(5000);
    await page.addInitScript(()=>{
      const listeners=new Set();
      window.commands=[];
      window.chrome={webview:{
        addEventListener(type,listener){if(type==='message')listeners.add(listener);},
        removeEventListener(type,listener){listeners.delete(listener);},
        postMessage(command){
          commands.push(command);
          if(command==='v1|ready')queueMicrotask(()=>listeners.forEach(listener=>
            listener({data:{version:1,type:'navigate',page:'applicationSettings',section:'about'}})));
        },
      }};
    });
    await page.goto(harness.origin);
    assert.equal(await page.title(),'Glimm');
    const about=page.locator('[data-settings-panel="about"]');
    await about.waitFor();
    assert.equal(await about.locator('.application-settings__brand-name').textContent(),'Glimm');
    const logo=about.locator('.application-settings__logo img');
    assert.equal(await logo.getAttribute('src'),'assets/glimm.svg');
    await logo.evaluate(img=>img.decode());
    const releases=about.locator('[data-support-action="open-releases"]');
    assert.equal(await releases.getAttribute('href'),'https://github.com/Starfie1d1272/Glimm/releases');
    await releases.click();
    assert.ok(await page.evaluate(()=>commands.some(c=>c.scope==='diagnostic-report'&&c.action==='open-releases')));
    await about.locator('[data-settings-legal]').click();
    assert.match(await about.innerText(),/AGPL-3\.0/);
    await page.locator('button[data-settings-section="general"]').click();
    assert.ok(await page.locator('[data-setting="autostart"]').isVisible());
    await page.locator('button[data-settings-section="support"]').click();
    const link=page.locator('[data-support-action="open-help"]');
    assert.equal(await link.getAttribute('href'),'https://github.com/Starfie1d1272/Glimm/issues');
    await link.click();
    assert.ok(await page.evaluate(()=>commands.some(c=>c.scope==='diagnostic-report'&&c.action==='open-help')));
  } finally {await harness.close();}
});
