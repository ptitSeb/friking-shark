// The browser's side of the web version: loading, saving and canvas size.
// The game's C++ code calls the functions in Module.page, see GameRunTimeLib/WebPage.cpp.
// Part of Friking Shark, web version, based on No Gravity's web version.
// SPDX-License-Identifier: GPL-3.0-or-later

'use strict';

const $ = (id) => document.getElementById(id);
const canvas = $('canvas');
const body = document.body.classList;

const STORAGE_PREFIX = 'frikingshark.';
// These are filled in by build.sh
const DATA_HASH = '@DATA_HASH@';
const DATA_SIZE = Number('@DATA_SIZE@');		// unpacked
const GAME_HASH = '@GAME_HASH@';
const MAX_PIXEL_RATIO = 2;

let running = false;


// ---------------------------------------------------------------- Messages

function showLoading(text) {
	$('progress').textContent = text;
	body.add('loading');
}

function hideLoading() {
	body.remove('loading');
	canvas.focus();
}

// Shows a message with a button. The game's picture stays visible behind it.
function showMessage(text, buttonText, onClick) {
	$('text').textContent = text;
	$('retry').textContent = buttonText;
	$('retry').onclick = () => {
		body.remove('message');
		onClick();
	};
	body.add('message');
}

function crash(text) {
	if (!running && body.contains('message'))
		return;					// keep the first message, it's the one that matters
	running = false;
	Touch.setPlaying(false);
	suspendAudio();
	showMessage(text, 'Reload', () => location.reload());
}

// Goes away by itself
function showNotice(text) {
	$('notice').textContent = text;
	$('notice').hidden = false;
	setTimeout(() => $('notice').hidden = true, 8000);
}


// ---------------------------------------------------------------- Download

// Kept in the Cache API under its hash, because browsers don't like to keep files this large in their own cache.
async function fetchData(url) {
	let cache = null;
	try {
		cache = await caches.open(`${STORAGE_PREFIX}data`);
		const cached = await cache.match(url);
		if (cached)
			return cached;
		for (const old of await cache.keys())
			await cache.delete(old);
	} catch (error) {			// private windows, and pages without https
		console.warn("Can't use the cache:", error);
		cache = null;
	}

	const response = await fetch(url);
	if (!response.ok)
		throw new Error(`${response.status} ${response.statusText}`);
	cache?.put(url, response.clone()).catch((error) => console.warn("Couldn't cache the data:", error));
	return response;
}

async function forgetData() {
	try {
		await caches.delete(`${STORAGE_PREFIX}data`);
	} catch {}					// (there's no cache in private windows)
}

async function downloadData() {
	const response = await fetchData(`data.tar.gz?${DATA_HASH}`);
	const total = Number(response.headers.get('Content-Length'));
	const reader = response.body.getReader();
	let received = 0;
	const packed = new ReadableStream({
		async pull(controller) {
			const { done, value } = await reader.read();
			if (done) {
				controller.close();
				return;
			}
			received += value.length;
			showLoading(`Loading… ${total ? `${Math.min(100, Math.floor(100 * received / total))}%` : `${(received / 1e6).toFixed(0)} MB`}`);
			controller.enqueue(value);
		},
		cancel: (reason) => reader.cancel(reason),
	});

	// The web server may have it unpacked by the browser already.
	const [head, all] = packed.tee();
	const headReader = head.getReader();
	const { value: start } = await headReader.read();
	headReader.cancel();
	const isPacked = start && start[0] === 0x1f && start[1] === 0x8b;
	const unpacked = (isPacked ? all.pipeThrough(new DecompressionStream('gzip')) : all).getReader();

	const data = new Uint8Array(DATA_SIZE);
	let size = 0;
	for (;;) {
		const { done, value } = await unpacked.read();
		if (done)
			break;
		if (size + value.length > DATA_SIZE)
			throw new Error('unexpected size');
		data.set(value, size);
		size += value.length;
	}
	if (size !== DATA_SIZE)
		throw new Error('incomplete');
	return data;
}

async function downloadDataWithRetries() {
	for (;;) {
		try {
			showLoading('Loading…');
			return await downloadData();
		} catch (error) {
			console.warn(error);
			await forgetData();
			await new Promise((resolve) =>
				showMessage(`Couldn't download the game's data.\n${error.message}`, 'Retry', resolve));
		}
	}
}

// The package is a tar file. Its files stay in the same memory, they are not copied.
function unpackFiles(FS, data) {
	const text = (start, length) => {
		const bytes = data.subarray(start, start + length);
		const end = bytes.indexOf(0);
		return String.fromCharCode(...(end < 0 ? bytes : bytes.subarray(0, end)));
	};
	for (let at = 0; at + 512 <= data.length && data[at];) {
		const path = `/${text(at + 345, 155)}/${text(at, 100)}`.replace('//', '/');
		const size = parseInt(text(at + 124, 12), 8);
		const slash = path.lastIndexOf('/');
		const folder = path.slice(0, slash);
		at += 512;
		FS.mkdirTree(folder);
		FS.createDataFile(folder || '/', path.slice(slash + 1), data.subarray(at, at + size), true, true, true);
		at += Math.ceil(size / 512) * 512;
	}
}


// ---------------------------------------------------------------- Saved files

let storageWarning = false;

function readStorage(key) {
	try {
		return localStorage.getItem(STORAGE_PREFIX + key);
	} catch (error) {
		console.warn(`Couldn't load ${key}:`, error);
		return null;
	}
}

// For the messages at the end
function savedText() {
	return storageWarning ? '' : '\nYour progress is saved.';
}

function writeStorage(key, text) {
	try {
		localStorage.setItem(STORAGE_PREFIX + key, text);
	} catch (error) {
		if (!storageWarning)
			showNotice("Your browser doesn't let the game save anything. Your progress will be lost when you leave.");
		storageWarning = true;
		console.warn(`Couldn't save ${key}:`, error);
	}
}


// ---------------------------------------------------------------- Audio

// The game's audio context isn't reachable from outside, so remember it when it's made.
const audioContexts = [];
for (const name of ['AudioContext', 'webkitAudioContext']) {
	const Original = window[name];
	if (Original)
		window[name] = class extends Original {
			constructor(...args) {
				super(...args);
				audioContexts.push(this);
			}
		};
}

function allAudioContexts() {
	return audioContexts.filter((context) => context.state !== 'closed');
}

function suspendAudio() {
	allAudioContexts().forEach((context) => context.suspend());
}

function resumeAudio() {
	allAudioContexts().forEach((context) => context.resume());
}


// ---------------------------------------------------------------- Canvas

// The game's picture fills the canvas, at the screen's resolution. Very fine screens get fewer pixels.
function canvasSize() {
	const ratio = Math.min(window.devicePixelRatio || 1, MAX_PIXEL_RATIO);
	return [canvas.clientWidth, canvas.clientHeight].map((size) => Math.max(16, Math.round(size * ratio)));
}

new ResizeObserver(() => {
	if (running)
		Module._WebSetCanvasSize(...canvasSize());
}).observe(canvas);

canvas.addEventListener('webglcontextlost', (event) => {
	event.preventDefault();
	crash(`The browser has reset the graphics. Please reload the page.${savedText()}`);
});
canvas.addEventListener('contextmenu', (event) => event.preventDefault());


// ---------------------------------------------------------------- Text input

// Only for touch screens, since the game can't open the keyboard of a phone.
// Returns whether it asks.
function askText(current, maxLength) {
	if (!body.contains('touch'))
		return false;
	$('nametext').maxLength = maxLength;
	$('nametext').value = current;
	body.add('name');
	$('nametext').focus();
	return true;
}

function closeText() {
	body.remove('name');
	$('nametext').blur();
	window.scrollTo(0, 0);			// the phone's keyboard may have moved the page
	canvas.focus();
}

$('name').addEventListener('submit', (event) => {
	event.preventDefault();
	closeText();
	// The game's fonts only have these characters.
	const text = $('nametext').value.normalize('NFKD').replace(/[^ -~]/g, '').trim();
	Module.ccall('WebSetText', null, ['string'], [text]);
});
// Keep the game from getting (and blocking) these keys.
for (const type of ['keydown', 'keyup', 'keypress'])
	$('name').addEventListener(type, (event) => event.stopPropagation());


// ---------------------------------------------------------------- Start

function onVisibilityChange() {
	if (!running)
		return;
	if (document.hidden) {
		Module._WebPageHidden();		// opens the game's menu and saves
		suspendAudio();
	} else {
		resumeAudio();
	}
}
document.addEventListener('visibilitychange', onVisibilityChange);

// Browsers want a click or touch for sound, and iOS wants one again after a phone call.
for (const type of ['pointerdown', 'pointerup', 'keydown'])
	window.addEventListener(type, () => {
		if (running && !document.hidden)
			resumeAudio();
	}, true);

async function start() {
	body.remove('start');
	body.add('loading');

	if (typeof DecompressionStream === 'undefined' || typeof WebAssembly === 'undefined'
			|| !document.createElement('canvas').getContext('webgl2')) {
		crash('This browser cannot run the game: it needs WebGL 2.');
		return;
	}

	let data = await downloadDataWithRetries();
	showLoading('Starting…');

	window.Module = {
		canvas,
		locateFile: (file) => `${file}?${GAME_HASH}`,
		print: (text) => console.log(text),
		printErr: (text) => console.warn(text),
		onAbort: (reason) => crash(`The game has crashed.\n${reason}`),
		page: {
			started() {
				running = true;
				Module._WebSetCanvasSize(...canvasSize());
				Module._WebSetTouch(body.contains('touch') ? 1 : 0);
				hideLoading();
			},
			setPlaying: (playing) => {
				body.toggle('game', playing);
				Touch.setPlaying(playing);
			},
			gameEnded: () => crash(`Thanks for playing!${savedText()}`),
			readStorage,
			writeStorage,
			askText,
			closeText,
		},
		onRuntimeInitialized() {
			unpackFiles(Module.FS, data);
			data = null;
			[canvas.width, canvas.height] = canvasSize();
			// Show the text above before the game blocks the page for a moment.
			requestAnimationFrame(() => setTimeout(() => {
				Module.callMain(new URLSearchParams(location.search).getAll('arg'));
			}));
		},
	};

	window.addEventListener('error', (event) => crash(`The game has crashed.\n${event.message}`));
	window.addEventListener('unhandledrejection', (event) => running || crash(`The game couldn't start.\n${event.reason}`));

	const script = document.createElement('script');
	script.src = `GameEngine.js?${GAME_HASH}`;
	script.onerror = () => crash("Couldn't download the game.");
	script.onload = () => {
		Touch.init({
			buttons: (bits) => running && Module._WebTouch(bits),
			device: (touch) => running && Module._WebSetTouch(touch ? 1 : 0),
		});
	};
	document.body.append(script);
}

$('play').onclick = start;
$('play').focus();
