// Touch controls. index.html has the keys and how they look.
// Part of Friking Shark, web version, based on No Gravity's web version.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Every finger is tracked on its own, and can slide from one key to another.
// Two arrows at once are possible: with two fingers, or with one between them.
// Menus don't need any keys: SDL makes mouse clicks out of touches on the picture.
// The keys disappear as soon as a real keyboard is used, and come back with the next touch.

'use strict';

const Touch = (() => {
	// Bit numbers of the buttons: keep in sync with GameRunTimeLib/WebPage.cpp
	const BUTTONS = ['up', 'down', 'left', 'right', 'fire', 'bomb', 'pause'];
	const DEAD_ZONE = 0.12;			// in the middle of the arrows, in parts of their size
	const SLOPE = Math.tan(Math.PI / 8);	// so that each of the 8 directions has an eighth of the circle

	const byId = (id) => document.getElementById(id);
	const fingers = new Map();		// pointer id -> names of the keys it's on
	let playing = false;
	let game = { buttons() {}, device() {} };

	// A finger that started on the arrows keeps steering, wherever it goes.
	function arrowsAt(x, y) {
		const box = byId('arrows').getBoundingClientRect();
		const dx = (x - box.x - box.width / 2) / box.width;
		const dy = (y - box.y - box.height / 2) / box.height;
		if (Math.hypot(dx, dy) < DEAD_ZONE)
			return [];
		const keys = [];
		if (Math.abs(dx) > Math.abs(dy) * SLOPE)
			keys.push(dx < 0 ? 'left' : 'right');
		if (Math.abs(dy) > Math.abs(dx) * SLOPE)
			keys.push(dy < 0 ? 'up' : 'down');
		return keys;
	}

	function keysAt(x, y) {
		const key = document.elementFromPoint(x, y)?.closest('#actions .key, #top .key');
		return key ? [key.id] : [];
	}

	function update() {
		const held = new Set([...fingers.values()].flatMap((finger) => finger.keys));
		let bits = 0;
		BUTTONS.forEach((name, bit) => {
			byId(name).classList.toggle('held', held.has(name));
			if (held.has(name))
				bits |= 1 << bit;
		});
		game.buttons(bits);
	}

	function place(finger, event) {
		finger.keys = (finger.steers ? arrowsAt : keysAt)(event.clientX, event.clientY);
		update();
	}

	function onDown(event) {
		if (event.pointerType === 'mouse' && !document.body.classList.contains('touch'))
			return;
		event.preventDefault();
		const finger = { steers: event.target.closest('#arrows') !== null, keys: [] };
		fingers.set(event.pointerId, finger);
		// Without this, we'd only hear about the finger while it's on the key where it started.
		event.target.releasePointerCapture?.(event.pointerId);
		place(finger, event);
	}

	function onMove(event) {
		const finger = fingers.get(event.pointerId);
		if (finger) {
			event.preventDefault();
			place(finger, event);
		}
	}

	function onUp(event) {
		if (fingers.delete(event.pointerId))
			update();
	}

	function releaseAll() {
		fingers.clear();
		update();
	}

	return {
		init(functions) {
			game = functions;
			byId('touch').addEventListener('pointerdown', onDown);
			window.addEventListener('pointermove', onMove, { passive: false });
			window.addEventListener('pointerup', onUp);
			window.addEventListener('pointercancel', onUp);
			window.addEventListener('blur', releaseAll);
			window.addEventListener('contextmenu', (event) => event.preventDefault());
		},

		// The keys are only there while playing.
		setPlaying(now) {
			if (playing === now)
				return;
			playing = now;
			if (!playing)
				releaseAll();			// or the key that opened the menu would stay held
		},

		setDevice(touch) {
			if (document.body.classList.contains('touch') !== touch) {
				document.body.classList.toggle('touch', touch);
				if (!touch)
					releaseAll();
				game.device(touch);
			}
		},
	};
})();

// Which device is in use? Known before the game starts, so that the page starts out right.
if (matchMedia('(pointer: coarse)').matches)
	document.body.classList.add('touch');
window.addEventListener('pointerdown', (event) => {
	if (event.pointerType === 'touch')
		Touch.setDevice(true);
}, true);
window.addEventListener('keydown', (event) => {
	if (!event.target.closest?.('#name'))		// (that's the keyboard on the screen)
		Touch.setDevice(false);
}, true);
