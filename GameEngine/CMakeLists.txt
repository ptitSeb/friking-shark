SET (SRCS_GAMEENGINE

	./GameEngine/GameEngine.h
	./GameEngine/resource.h
	./GameEngine/StdAfx.h

	./GameEngine/GameEngine.cpp
	./GameEngine/StdAfx.cpp
)

if(EMSCRIPTEN)
	# The page (web/page.js) starts the game once it has unpacked the data.
	ADD_LINK_OPTIONS(
		-sENVIRONMENT=web
		-sMIN_WEBGL_VERSION=2 -sMAX_WEBGL_VERSION=2
		-sINITIAL_MEMORY=134217728 -sALLOW_MEMORY_GROWTH=1 -sSTACK_SIZE=1048576
		-sFORCE_FILESYSTEM=1
		-sEXPORTED_RUNTIME_METHODS=FS,callMain,ccall,stringToNewUTF8,UTF8ToString
		-sINVOKE_RUN=0
	)
endif()

if(MACOS)
ADD_EXECUTABLE ( GameEngine MACOSX_BUNDLE ${SRCS_GAMEENGINE} )
else()
ADD_EXECUTABLE ( GameEngine ${SRCS_GAMEENGINE} )
endif()

if(STATIC_BUILD)
	if(SDL)
	SET(LIBS_GAMEGRAPHICS 
		${SDL2_LIBRARIES}
	)
	else()
	SET(LIBS_GAMEGRAPHICS 
		${XINERAMA_LIBRARY}
		${XRANDR_LIBARY}
	)
	endif()

	if(GSALT)
	SET (LIBS_GAMEGRAPHICS ${LIBS_GAMEGRAPHICS} gsalt)
	endif()

TARGET_LINK_LIBRARIES (
		GameEngine
	-Wl,--whole-archive
	GameGUILib
	GameEntityLib
	VectorLib
	GameRunTimeLib
	GameRunTime
	AirUnitTypes
	AnimationSystems
	BonusTypes
	GroundUnitTypes
	GameGraphics
	GameGUI
	GameManagers
	GUISystems
	ParticleSystems
	PlayAreaElements
	SoundSystems
	WeaponTypes
	# They have classes with the same names as the game's, the first ones are used.
	${TOOL_SYSTEMS}
	-Wl,--no-whole-archive
	${OPENAL_LIBRARY}
	${OPENGL_LIBRARY}
	${LIBS_GAMEGRAPHICS}
	${VORBISFILE_LIBRARY}
	${VORBIS_LIBRARY}
	${OGG_LIBRARY}
)
else()
if(SDL)
	SET(LIBS_GAMEENGINE ${SDL2_LIBRARIES})
else()
	SET(LIBS_GAMEENGINE "")
endif()
TARGET_LINK_LIBRARIES (
    	GameEngine
	GameGUILib
	GameEntityLib
	VectorLib
	GameRunTime
	GameRunTimeLib
	${OPENAL_LIBRARY}
	${OPENGL_LIBRARY}
	${LIBS_GAMEENGINE}
)
endif()