How to build:

1) Install the following packages (names as in Debian and Ubuntu):

	cmake
	g++
	libgl-dev
	libx11-dev
	libxrandr-dev
	libopenal-dev
	libogg-dev
	libvorbis-dev

   For the SDL version also libsdl2-dev and libsdl2-ttf-dev, and use
   "cmake -DSDL=ON ." in the next step.

2) Run "cmake ."

3) Run "make". Faster with make -j<number of cpus> :)

Web version:

	1) Install the Emscripten SDK, https://emscripten.org (made with version 6.0.12).

	2) Run "EMSDK=<path of the SDK> web/build.sh". A native C++ compiler is
	   needed too, for a tool that prepares the data.

	3) Put the files in build-web/dist on a web server. They don't work when
	   opened from disk. To try it: "python3 -m http.server -d build-web/dist"

	It needs a browser with WebGL 2. Space fires, B drops a bomb (Options
	changes the keys), and phones and tablets get touch controls. Options, saved games and
	high scores stay in the browser (localStorage).

	"web/test.mjs" tests it with Node 22+ and a Chromium based browser, for
	example "BROWSER=chromium web/test.mjs". See also docs/web-performance.md.

How to use:

Change to Demo/Bin/Release

	Play the game: ./GameEngine
	Scenario Editor: ./GameEngine ScenarioEditor
	Formation Editor: ./GameEngine FormationEditor
	Entity Editor: ./GameEngine EntityEditor

Scenario Editor Keys:

	Edit mode:
		ASWD/Arrows: FPS-like movement.
		Ctrl+ASWD/Arrows: Rotate camera
		R: Up
		F: Down
		Home: Focus selected entity, formation or the whole scenario.
		Insert: Add a new route point to an entity
		Supr: Remove selected route point

	Game simulation mode:
		ASWD/Arrows: Move player.
		Ctrl: Fire bullets (unlimmited ammo)
		Alt: Fire bomb (uses ammo)
		Pause: Pause/Resume the game
		Space: Process just one frame and pause.
	
	Mode change:
		P: 	Show/Hide game simulation starting position
		F5: Start/Restart game simulation 
		Shit+F5: End game simulation 
		F1: Switch between edition and game simulation cameras. Useful to view the game from any perspective.

	File:
		F3: Open
		F2: Save

	Rendering:
		H: Activate/Deactivate shaders
		T: Activate/Deactivate textures
		L: Activate/Deactivate solid/wireframe
		I: Activate/Deactivate lighting
		O: Activate/Deactivate shadows
		B: Activate/Deactivate blending
		G: Activate/Deactivate fog

	

