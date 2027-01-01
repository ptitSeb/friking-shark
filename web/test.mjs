#!/usr/bin/env node
// Tests of the web version, needs Node 22+ and a Chromium based browser (thorium-browser, or $BROWSER).
// Part of Friking Shark, web version, based on No Gravity's web version.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// usage: web/test.mjs [scenario...]		(all scenarios by default, they run at the same time)
//
// Screenshots go to build-web/test. Any console error, exception or WebGL error is a failure.

import { spawn } from 'node:child_process';
import { createServer } from 'node:http';
import { createReadStream, existsSync, mkdirSync, mkdtempSync, readFileSync, rmSync, statSync, writeFileSync } from 'node:fs';
import { dirname, extname, join, normalize } from 'node:path';
import { fileURLToPath } from 'node:url';

const ROOT = join(dirname(fileURLToPath(import.meta.url)), '..');
const DIST = process.env.DIST || join(ROOT, 'build-web/dist');
const OUT = join(ROOT, 'build-web/test');
const PROFILES = join(ROOT, 'build-web/profiles');
const BROWSER = process.env.BROWSER || 'thorium-browser';
const TYPES = { '.html': 'text/html', '.js': 'text/javascript', '.wasm': 'application/wasm', '.png': 'image/png',
	'.txt': 'text/plain', '.md': 'text/plain' };

export const sleep = (ms) => new Promise((resolve) => setTimeout(resolve, ms));

export function serve({ failData = 0 } = {}) {
	const state = { requests: [], failData };
	const server = createServer((request, response) => {
		const path = normalize(decodeURIComponent(new URL(request.url, 'http://x').pathname));
		const file = join(DIST, path === '/' ? 'index.html' : path);
		state.requests.push(path);
		if (path === '/data.tar.gz' && state.failData-- > 0) {
			response.writeHead(503).end();
			return;
		}
		if (!file.startsWith(DIST) || !existsSync(file)) {
			response.writeHead(404).end();
			return;
		}
		response.writeHead(200, { 'Content-Type': TYPES[extname(file)] || 'application/octet-stream',
			'Content-Length': statSync(file).size });
		createReadStream(file).pipe(response);
	});
	return new Promise((resolve) => server.listen(0, '127.0.0.1', () =>
		resolve({ ...state, state, url: `http://127.0.0.1:${server.address().port}/`, close: () => server.close() })));
}

export class Page {
	static all = new Set();
	static async open(name, url, { mobile = null, init = '', flags = [] } = {}) {
		const page = new Page();
		page.name = name;
		page.server = url;
		Page.all.add(page);
		page.errors = [];
		page.log = [];
		page.handlers = new Map();
		mkdirSync(PROFILES, { recursive: true });		// not in /tmp, which can be too small for the browser's cache
		page.profile = mkdtempSync(join(PROFILES, 'profile-'));
		page.process = spawn(BROWSER, ['--headless=new', '--ignore-gpu-blocklist', '--enable-gpu',
			'--mute-audio', '--no-first-run', '--autoplay-policy=no-user-gesture-required',
			'--remote-debugging-port=0', `--user-data-dir=${page.profile}`,
			`--window-size=1280,820`, ...flags, 'about:blank'], { stdio: 'ignore' });
		page.exited = new Promise((resolve) => page.process.once('exit', resolve));

		const portFile = join(page.profile, 'DevToolsActivePort');
		for (let i = 0; !existsSync(portFile) || !readFileSync(portFile, 'utf8').includes('\n'); i++) {
			if (i > 150)
				throw new Error("the browser didn't start");
			await sleep(100);
		}
		const port = readFileSync(portFile, 'utf8').split('\n')[0];
		const targets = await (await fetch(`http://127.0.0.1:${port}/json`)).json();
		page.socket = new WebSocket(targets.find((target) => target.type === 'page').webSocketDebuggerUrl);
		await new Promise((resolve, reject) => {
			page.socket.onopen = resolve;
			page.socket.onerror = reject;
		});
		page.pending = new Map();
		page.id = 0;
		page.socket.onmessage = ({ data }) => page.onMessage(JSON.parse(data));

		await Promise.all(['Page', 'Runtime', 'Log', 'Network'].map((domain) => page.send(`${domain}.enable`)));
		if (mobile) {
			await page.send('Emulation.setDeviceMetricsOverride', { ...mobile, deviceScaleFactor: 2, mobile: true,
				screenWidth: mobile.width, screenHeight: mobile.height });
			await page.send('Emulation.setTouchEmulationEnabled', { enabled: true, maxTouchPoints: 5 });
		} else {
			await page.send('Emulation.setDeviceMetricsOverride', { width: 1280, height: 720, deviceScaleFactor: 1, mobile: false });
		}
		if (init)
			await page.send('Page.addScriptToEvaluateOnNewDocument', { source: init });
		await page.goto(url);
		return page;
	}

	onMessage(message) {
		if (message.id) {
			const { resolve, reject } = this.pending.get(message.id);
			this.pending.delete(message.id);
			message.error ? reject(new Error(message.error.message)) : resolve(message.result);
			return;
		}
		const { method, params } = message;
		if (method === 'Runtime.consoleAPICalled') {
			const text = params.args.map((arg) => arg.value ?? arg.description ?? '').join(' ');
			this.log.push(text);
			if (params.type === 'error' || /glError|not supported:|INVALID_|GL error|InfoLog[^]*(error|warning)/i.test(text))
				this.errors.push(text);
		} else if (method === 'Runtime.exceptionThrown') {
			const details = params.exceptionDetails;
			this.errors.push(details.exception?.description || details.text);
		} else if (method === 'Log.entryAdded' && (params.entry.level === 'error' || /WebGL|GL_/.test(params.entry.text))) {
			this.errors.push(`${params.entry.text} ${params.entry.url || ''}`);
		}
		this.handlers.get(method)?.(params);
	}

	send(method, params = {}) {
		return new Promise((resolve, reject) => {
			this.pending.set(++this.id, { resolve, reject });
			this.socket.send(JSON.stringify({ id: this.id, method, params }));
		});
	}

	async eval(expression) {
		const { result, exceptionDetails } = await this.send('Runtime.evaluate',
			{ expression, awaitPromise: true, returnByValue: true, userGesture: true });
		if (exceptionDetails)
			throw new Error(exceptionDetails.exception?.description || exceptionDetails.text);
		return result.value;
	}

	async goto(url) {
		const loaded = new Promise((resolve) => this.handlers.set('Page.loadEventFired', resolve));
		await this.send('Page.navigate', { url });
		await loaded;
	}

	async until(what, expression, seconds = 60) {
		for (const end = Date.now() + seconds * 1000; Date.now() < end; await sleep(100))
			if (await this.eval(expression))
				return;
		await this.screenshot('timeout');
		throw new Error(`timeout: ${what}`);
	}

	async untilLog(pattern, seconds = 60) {
		for (const end = Date.now() + seconds * 1000; Date.now() < end; await sleep(100))
			if (this.log.some((line) => pattern.test(line)))
				return;
		await this.screenshot('timeout');
		throw new Error(`timeout: ${pattern}`);
	}

	async screenshot(name) {
		const { data } = await this.send('Page.captureScreenshot', { format: 'png' });
		mkdirSync(OUT, { recursive: true });
		const file = join(OUT, `${this.name}-${name}.png`);
		writeFileSync(file, Buffer.from(data, 'base64'));
		return file;
	}

	// Position in the page of a point on the canvas, in parts of its size.
	async point(x, y) {
		const rect = await this.eval(`(() => { const r = document.getElementById('canvas').getBoundingClientRect();
			return [r.x, r.y, r.width, r.height]; })()`);
		return { x: rect[0] + x * rect[2], y: rect[1] + y * rect[3] };
	}

	async click(x, y) {
		const at = await this.point(x, y);
		await this.send('Input.dispatchMouseEvent', { type: 'mouseMoved', ...at });
		await sleep(120);
		await this.send('Input.dispatchMouseEvent', { type: 'mousePressed', button: 'left', clickCount: 1, ...at });
		await sleep(80);
		await this.send('Input.dispatchMouseEvent', { type: 'mouseReleased', button: 'left', clickCount: 1, ...at });
		await sleep(120);
	}

	touch(type, ...touchPoints) {
		return this.send('Input.dispatchTouchEvent', { type, touchPoints });
	}

	async tapAt(at) {
		await this.touch('touchStart', at);
		await sleep(60);
		await this.touch('touchEnd');
		await sleep(150);
	}

	async tap(x, y) {
		await this.tapAt(await this.point(x, y));
	}

	center(id) {
		return this.eval(`(() => { const r = document.getElementById('${id}').getBoundingClientRect();
			return { x: r.x + r.width / 2, y: r.y + r.height / 2 }; })()`);
	}

	async key(key, code, vk, ms = 80) {
		const params = { key, code, windowsVirtualKeyCode: vk, nativeVirtualKeyCode: vk };
		await this.send('Input.dispatchKeyEvent', { type: 'rawKeyDown', ...params });
		await sleep(ms);
		await this.send('Input.dispatchKeyEvent', { type: 'keyUp', ...params });
		await sleep(80);
	}

	async play() {
		await this.eval(`document.body.classList.contains('start') || document.body.classList.contains('message') ? document.getElementById('play').click() : 0`);
		await this.until('game start', `document.body.className.includes('start') === false && !document.body.classList.contains('loading') || document.body.classList.contains('message')`);
		if (await this.eval(`document.body.classList.contains('message')`))
			throw new Error(await this.eval(`document.getElementById('text').textContent`));
	}

	async type(text) {
		for (const key of text) {
			const params = { key, code: `Key${key.toUpperCase()}`, windowsVirtualKeyCode: key.toUpperCase().charCodeAt(0) };
			await this.send('Input.dispatchKeyEvent', { type: 'keyDown', text: key, ...params });
			await sleep(50);
			await this.send('Input.dispatchKeyEvent', { type: 'keyUp', ...params });
			await sleep(50);
		}
	}

	async close() {
		Page.all.delete(this);
		await this.send('Browser.close').catch(() => {});
		await Promise.race([this.exited, sleep(5000)]);
		this.process.kill();
		rmSync(this.profile, { recursive: true, force: true, maxRetries: 5, retryDelay: 200 });
	}
}


// ---------------------------------------------------------------- Scenarios

const LANDSCAPE = { width: 844, height: 390 };
const PORTRAIT = { width: 390, height: 844 };
const CODES = { Enter: 13, Escape: 27, ArrowLeft: 37, ArrowUp: 38, ArrowRight: 39, ArrowDown: 40, Space: 32, KeyB: 66, KeyX: 88 };

function check(what, condition) {
	if (!condition)
		throw new Error(`failed: ${what}`);
}

// Names like those in CODES. The game needs some time for its next menu.
async function keys(page, ...names) {
	for (const name of names) {
		await page.key(name === 'Space' ? ' ' : name.replace('Key', '').toLowerCase(), name, CODES[name]);
		await sleep(350);
	}
}
const down = (times) => Array(times).fill('ArrowDown');

const playing = (page) => page.until('playing', `document.body.classList.contains('game')`, 20);
const notPlaying = (page) => page.until('menu', `!document.body.classList.contains('game')`, 5);
const saved = (page, name = 'PlayerProfiles') => page.eval(`localStorage.getItem('frikingshark.${name}') || ''`);

// Presses a key and holds it
const hold = (page, name, type) => page.send('Input.dispatchKeyEvent',
	{ type, key: name, code: name, windowsVirtualKeyCode: CODES[name], nativeVirtualKeyCode: CODES[name] });

// A player in the middle of the first level, with this many lives.
async function withSavedGame(lives) {
	const profile = readFileSync(join(ROOT, 'web/Player/PlayerProfiles.cfg'), 'latin1')
		.replace(/Level=-1/, 'Level=0').replace(/Checkpoint=-1/, 'Checkpoint=2').replace(/Lives=\d/, `Lives=${lives}`)
		.replace(/Points=0/, 'Points=123450');
	return `if (!localStorage.getItem('frikingshark.PlayerProfiles'))
		localStorage.setItem('frikingshark.PlayerProfiles', ${JSON.stringify(profile)})`;
}

// Shows a hidden tab to the page, like another tab in front of it.
const setHidden = (page, hidden) => page.eval(`Object.defineProperty(document, 'hidden', { configurable: true, get: () => ${hidden} });
	document.dispatchEvent(new Event('visibilitychange'))`);

const audioStates = (page) => page.eval(`allAudioContexts().map((context) => context.state).join()`);

async function touchScenario(name, server, mobile) {
	const page = await Page.open(name, server.url, { mobile, init: await withSavedGame(3) });
	const portrait = mobile.height > mobile.width;
	const visible = (id) => page.eval(`document.getElementById('${id}').checkVisibility({ visibilityProperty: true })`);
	const held = () => page.eval(`[...document.querySelectorAll('#touch .held')].map((key) => key.id).sort().join()`);
	await page.screenshot('start');
	await page.play();
	await sleep(1000);
	check('no keys in the menu', !await visible('fire'));
	await page.screenshot('menu');
	await page.tap(0.5, portrait ? 0.405 : 0.34);			// Continue
	await playing(page);
	await sleep(1500);
	check('keys are there', await visible('fire') && await visible('up') && await visible('pause'));
	await page.screenshot('playing');

	// The arrows, all eight directions, sliding
	const box = await page.eval(`(() => { const r = document.getElementById('arrows').getBoundingClientRect(); return [r.x, r.y, r.width, r.height]; })()`);
	const arrow = (x, y, id = 1) => ({ x: box[0] + box[2] * (0.5 + x * 0.35), y: box[1] + box[3] * (0.5 + y * 0.35), id });
	await page.touch('touchStart', arrow(-1, 0));
	check(`left, not ${await held()}`, await held() === 'left');
	for (const [x, y, expected] of [[-1, -1, 'left,up'], [0, -1, 'up'], [1, -1, 'right,up'], [1, 0, 'right'],
			[1, 1, 'down,right'], [0, 1, 'down'], [-1, 1, 'down,left'], [0, 0, ''], [-3, 0, 'left']]) {
		await page.touch('touchMove', arrow(x, y));
		await sleep(80);							// (moves arrive with the next frame)
		check(`${expected || 'nothing'}, not ${await held()}`, await held() === expected);
	}

	// Two fingers: fly and fire, then slide to the bomb
	const fire = { ...await page.center('fire'), id: 2 };
	const bomb = { ...await page.center('bomb'), id: 2 };
	await page.touch('touchStart', arrow(-1, -1), fire);
	check(`fire with two arrows, not ${await held()}`, await held() === 'fire,left,up');
	await sleep(700);
	await page.screenshot('fire');
	await page.touch('touchMove', arrow(-1, -1), bomb);
	await sleep(80);
	check(`bomb with two arrows, not ${await held()}`, await held() === 'bomb,left,up');
	await sleep(600);
	await page.screenshot('bomb');
	await page.touch('touchEnd');
	check('all is released', await held() === '');

	// Pause, and continue by touching the menu
	await page.tapAt(await page.center('pause'));
	await notPlaying(page);
	await sleep(500);
	check('no keys in the game menu', !await visible('fire'));
	await page.screenshot('paused');
	await page.tap(0.5, portrait ? 0.435 : 0.39);			// Continue
	await playing(page);

	// Turn the phone
	await page.send('Emulation.setDeviceMetricsOverride', { width: mobile.height, height: mobile.width, deviceScaleFactor: 3, mobile: true,
		screenWidth: mobile.height, screenHeight: mobile.width });
	await sleep(1000);
	await page.screenshot('turned');
	const [width, height] = await page.eval(`[canvas.width, canvas.height]`);
	const [cssWidth, cssHeight] = await page.eval(`[canvas.clientWidth, canvas.clientHeight]`);
	check(`2 pixels per point at most: ${width}x${height} for ${cssWidth}x${cssHeight}`, width === cssWidth * 2 && height === cssHeight * 2);

	// A keyboard hides the keys, a touch brings them back
	await keys(page, 'ArrowUp');
	check('a real key hides the keys', !await visible('fire'));
	await page.tap(0.5, 0.5);
	check('a touch brings them back', await visible('fire'));
	return page;
}

const SCENARIOS = {
	// All dialogs, by keyboard. Settings are saved.
	async menus(server) {
		const page = await Page.open('menus', server.url);
		const text = await page.eval(`document.getElementById('start').innerText`);
		for (const part of ['Click here to load', 'MB download', 'Space', 'Escape', 'Javier Martin Garcia', 'GPL-3.0-or-later'])
			check(`start screen says "${part}"`, text.includes(part));
		for (const link of await page.eval(`[...document.querySelectorAll('#start a')].map((a) => a.getAttribute('href')).filter((a) => !a.startsWith('http'))`))
			check(`link ${link}`, (await fetch(server.url + link)).ok);
		await page.screenshot('start');
		await page.play();
		await sleep(1000);
		const context = await page.eval(`canvas.getContext('webgl2')?.constructor.name`);
		check(`WebGL 2 is used, not ${context}`, context === 'WebGL2RenderingContext');
		check('sound is on', (await audioStates(page)) === 'running');
		await page.screenshot('main');

		await keys(page, 'ArrowDown', 'Enter');				// Options, since there's no game to continue or load
		await page.screenshot('options');
		await keys(page, 'Enter');
		await page.screenshot('option1');
		await keys(page, 'Escape', 'ArrowDown', 'Enter');
		await page.screenshot('option2');
		await keys(page, 'Escape', 'Escape');
		check('settings are saved', (await saved(page)).includes('KeyboardMapping'));
		await keys(page, 'ArrowDown', 'Enter');
		await page.screenshot('scores');
		await keys(page, 'Escape', 'ArrowDown', 'Enter');
		await page.screenshot('credits');
		await keys(page, 'Escape');
		await page.screenshot('end');
		return page;
	},

	// Another key for firing, a new game, pause, hidden tab, save, and load after a reload.
	async play(server) {
		const page = await Page.open('play', server.url);
		await page.play();
		await sleep(1000);
		await keys(page, 'Enter', 'Enter');					// New Game, Go!
		await playing(page);
		await page.screenshot('start');
		check('the new game is saved', /CurrentGame[^}]*Level=0/.test(await saved(page)));
		await sleep(6000);									// taking off
		await hold(page, 'Space', 'rawKeyDown');
		await hold(page, 'ArrowLeft', 'rawKeyDown');
		await sleep(900);
		await page.screenshot('fire');
		await hold(page, 'Space', 'keyUp');
		await hold(page, 'ArrowLeft', 'keyUp');
		await keys(page, 'KeyB');
		await sleep(400);
		await page.screenshot('bomb');

		await keys(page, 'Escape');
		await notPlaying(page);
		await page.screenshot('menu');
		await keys(page, 'ArrowDown', 'Enter');				// Save
		await page.screenshot('save');
		await keys(page, 'Enter');
		await playing(page);
		check('the game is saved', /SavedGames\s*{\s*Item/.test(await saved(page)));

		await sleep(3500);
		await setHidden(page, true);
		await notPlaying(page);
		check('a hidden page is silent', (await audioStates(page)) === 'suspended');
		await setHidden(page, false);
		await sleep(300);
		check('and then not any more', (await audioStates(page)) === 'running');
		await page.screenshot('hidden');

		await page.goto(server.url);
		await page.play();
		await sleep(1000);
		check('data comes from the cache', server.requests.filter((path) => path.endsWith('.gz')).length === 1);
		await page.screenshot('reloaded');
		await keys(page, 'ArrowDown', 'ArrowDown', 'Enter');	// Load
		await page.screenshot('load');
		await keys(page, 'Enter');
		await playing(page);
		await sleep(500);
		await page.screenshot('loaded');
		return page;
	},

	// The last life, then the name for the high scores.
	async gameover(server) {
		const page = await Page.open('gameover', server.url, { init: await withSavedGame(1) });
		await page.play();
		await sleep(1000);
		await keys(page, 'ArrowDown', 'Enter');				// Continue
		await playing(page);
		await sleep(1000);
		await page.screenshot('start');
		await page.until('game over', `!document.body.classList.contains('game')`, 90);
		await sleep(1000);
		await page.screenshot('over');
		await keys(page, 'Enter');
		await sleep(700);
		await page.type('ada');
		await page.screenshot('name');
		await keys(page, 'Enter');
		await sleep(5000);
		await page.screenshot('after');
		check('the name is saved', /Name=ada\s+Score=1\d\d\d\d\d/.test(await saved(page, 'HighScores')));
		check('there is nothing to continue', /CurrentGame[^}]*Level=-1/.test(await saved(page)));
		return page;
	},

	// The same on a phone
	async phonename(server) {
		const page = await Page.open('phonename', server.url, { mobile: PORTRAIT, init: await withSavedGame(1) });
		await page.play();
		await sleep(1000);
		await page.tap(0.5, 0.405);							// Continue
		await playing(page);
		await page.until('game over', `!document.body.classList.contains('game')`, 90);
		await sleep(1000);
		await page.tap(0.5, 0.5);
		await page.until('name', `document.body.classList.contains('name')`, 20);
		await sleep(500);
		await page.screenshot('asked');
		await page.eval(`document.getElementById('nametext').value = 'Zoë B'`);
		await page.tapAt(await page.eval(`(() => { const r = document.querySelector('#name button').getBoundingClientRect(); return { x: r.x + 10, y: r.y + 10 }; })()`));
		await sleep(600);
		await page.screenshot('entered');
		check('the text field is gone', !await page.eval(`document.body.classList.contains('name')`));
		await sleep(5000);
		check('the name is saved', /Name="?Zoe B"?\s/.test(await saved(page, 'HighScores')));
		return page;
	},

	landscape: (server) => touchScenario('landscape', server, LANDSCAPE),
	portrait: (server) => touchScenario('portrait', server, PORTRAIT),

	// A download that fails at first, and a browser that doesn't save anything.
	async trouble(server) {
		server.state.failData = 1;
		const page = await Page.open('trouble', server.url, { init:
			`Storage.prototype.setItem = () => { throw new Error('no storage'); }; Object.defineProperty(window, 'caches', { get() { throw new Error('no cache'); } });` });
		await page.eval(`document.getElementById('play').click()`);
		await page.until('message', `document.body.classList.contains('message')`, 20);
		await page.screenshot('download');
		check('download error', (await page.eval(`document.getElementById('text').textContent`)).includes("Couldn't download"));
		page.errors = [];
		await page.eval(`document.getElementById('retry').click()`);
		await page.play();
		await sleep(1000);
		await keys(page, 'ArrowDown', 'Enter', 'Escape');
		check('notice', !await page.eval(`document.getElementById('notice').hidden`));
		await page.screenshot('notice');
		await page.eval(`canvas.getContext('webgl2').getExtension('WEBGL_lose_context').loseContext()`);
		await page.until('message', `document.body.classList.contains('message')`, 5);
		await page.screenshot('lost');
		page.errors = page.errors.filter((text) => !/CONTEXT_LOST|context lost/i.test(text));
		return page;
	},
};

async function run(name) {
	const server = await serve();
	let page;
	const started = Date.now();
	try {
		page = await SCENARIOS[name](server);
		check(`no errors in the console, but got:\n${[...new Set(page.errors)].slice(0, 5).join('\n')}`, !page.errors.length);
		console.log(`ok      ${name} (${((Date.now() - started) / 1000).toFixed(0)} s)`);
		return true;
	} catch (error) {
		console.log(`FAILED  ${name} (${((Date.now() - started) / 1000).toFixed(0)} s): ${error.message}`);
		for (const other of Page.all)
			if (other.server === server.url && other.errors.length)
				console.log([...new Set(other.errors)].slice(0, 5).join('\n'));
		return false;
	} finally {
		await Promise.all([...Page.all].filter((other) => other.server === server.url).map((other) => other.close()));
		server.close();
	}
}

if (process.argv[1] === fileURLToPath(import.meta.url)) {
	const names = process.argv.length > 2 ? process.argv.slice(2) : Object.keys(SCENARIOS);
	const results = await Promise.all(names.map(run));
	process.exit(results.every(Boolean) ? 0 : 1);
}
