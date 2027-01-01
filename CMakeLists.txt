# $Revision$ $Date$ $Author$

CMAKE_MINIMUM_REQUIRED(VERSION 3.10...4.0)

PROJECT (frikingshark)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
	set(CMAKE_BUILD_TYPE Release CACHE STRING "Release, RelWithDebInfo, Debug or MinSizeRel" FORCE)
endif()

option(PANDORA "Set to ON if targeting an OpenPandora device" ${PANDORA})
option(MACOS "Set to ON if targeting a MAC" ${MACOS})
option(AMIGAOS4 "Set to ON if targeting an Amiga computer with OS4.x" ${AMIGAOS4})
option(GSALT "Set to ON for using libgsalt to reduce triangle count" ${GSALT})
option(SDL "Set to ON for using SDL2 instead of X11" ${SDL})
option(STATIC_BUILD "Set to ON for a Static build" ${STATIC_BUILD})

if(EMSCRIPTEN)
	# The web version, see web/build.sh.
	set(SDL ON)
	set(STATIC_BUILD ON)
	add_definitions(-DUSE_SDL2)
	set(WEB_PORTS --use-port=sdl2 --use-port=vorbis --use-port=ogg)
	add_compile_options(${WEB_PORTS})
	add_link_options(${WEB_PORTS})
	set(OPENAL_LIBRARY openal)
	if(CMAKE_BUILD_TYPE STREQUAL "Debug")
		add_link_options(-sGL_ASSERTIONS=1 -sASSERTIONS=2)
	endif()
elseif(NOT SDL)
	FIND_PACKAGE ( X11 REQUIRED )
	FIND_LIBRARY (XRANDR_LIBARY Xrandr /usr/local/lib /usr/lib /sw/lib)
	FIND_LIBRARY (XINERAMA_LIBRARY Xinerama /usr/local/lib /usr/lib /sw/lib)
else()
	if(NOT AMIGAOS4)
		FIND_PACKAGE(SDL2 REQUIRED)
		INCLUDE_DIRECTORIES(${SDL2_INCLUDE_DIRS})
		#add SDL2_ttf
		SET(SDL2_LIBRARIES ${SDL2_LIBRARIES} SDL2_ttf-2.0)
	endif()
	add_definitions(-DUSE_SDL2)
endif()
if(NOT EMSCRIPTEN)
# libGL has the extensions, libOpenGL has not.
set(OpenGL_GL_PREFERENCE LEGACY)
FIND_PACKAGE ( OpenGL REQUIRED )
FIND_PACKAGE ( OpenAL REQUIRED )
# The library with the basic functions only, GLU isn't used.
if(OPENGL_gl_LIBRARY)
	set(OPENGL_LIBRARY ${OPENGL_gl_LIBRARY})
endif()
if(PANDORA)
 FIND_LIBRARY (VORBISFILE_LIBRARY vorbisidec /usr/local/lib /usr/lib /sw/lib)
 FIND_LIBRARY (VORBIS_LIBRARY vorbisidec /usr/local/lib /usr/lib /sw/lib)
else()
 FIND_LIBRARY (VORBISFILE_LIBRARY vorbisfile /usr/local/lib /usr/lib /sw/lib)
 FIND_LIBRARY (VORBIS_LIBRARY vorbis /usr/local/lib /usr/lib /sw/lib)
endif()
FIND_LIBRARY (OGG_LIBRARY ogg /usr/local/lib /usr/lib /sw/lib)
endif()

# FIND_PACKAGE ( Vorbis REQUIRED )
set(CMAKE_SHARED_LIBRARY_PREFIX )
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR}/Demo/Bin/Release/)
set(EXECUTABLE_OUTPUT_PATH ${PROJECT_BINARY_DIR}/Demo/Bin/Release/)

if(PANDORA)
	add_definitions(-DPANDORA)
endif()
if(AMIGAOS4)
	add_definitions(-DAMIGAOS4)
	set(STATIC_BUILD ON)
endif()
if(GSALT)
    add_definitions(-DUSE_GSALT)
endif()
if(STATIC_BUILD)
    add_definitions(-DSTATIC_BUILD)
else()
    # The modules are shared libraries, and the static ones are linked into them.
    set(CMAKE_POSITION_INDEPENDENT_CODE ON)
endif()


# Libraries
INCLUDE_DIRECTORIES (
	./VectorLib
	./GameManagers
	./GameEntityLib
	./GameGUI
	./GameGUILib
	./GameGraphics
	./GameRunTime
	./GameRunTimeLib
	./PlayAreaElements
	./AnimationSystems
	./ParticleSystems
	./SoundSystems
)

# Sources

if(NOT EMSCRIPTEN)
	# Editors and test tools
	set(TOOL_SYSTEMS IATestSystems BSPDebugger EntityEditor FormationEditor ScenarioEditor)
	INCLUDE ( ./BSPDebugger/CMakeLists.txt )
	INCLUDE ( ./EntityEditor/CMakeLists.txt )
	INCLUDE ( ./FormationEditor/CMakeLists.txt )
	INCLUDE ( ./IATestSystems/CMakeLists.txt )
	INCLUDE ( ./ScenarioEditor/CMakeLists.txt )
endif()

INCLUDE ( ./AirUnitTypes/CMakeLists.txt )
INCLUDE ( ./AnimationSystems/CMakeLists.txt )
INCLUDE ( ./BonusTypes/CMakeLists.txt )
INCLUDE ( ./GameEngine/CMakeLists.txt )
INCLUDE ( ./GameGraphics/CMakeLists.txt )
INCLUDE ( ./GameGUI/CMakeLists.txt )
INCLUDE ( ./GameManagers/CMakeLists.txt )
INCLUDE ( ./GameRunTime/CMakeLists.txt )
INCLUDE ( ./GroundUnitTypes/CMakeLists.txt )
INCLUDE ( ./GUISystems/CMakeLists.txt )
INCLUDE ( ./ParticleSystems/CMakeLists.txt )
INCLUDE ( ./PlayAreaElements/CMakeLists.txt )
INCLUDE ( ./SoundSystems/CMakeLists.txt )
INCLUDE ( ./WeaponTypes/CMakeLists.txt )

#IF (NOT WINDOWS)
#	ADD_DEFINITIONS(-D_GNU_SOURCE=1 -D_REENTRANT -DGCC_SYMBOLS_PRIVATE_EXTERN=0)
#ELSE (NOT WINDOWS)
#	ADD_DEFINITIONS(-D_SCL_SECURE_NO_WARNINGS )
#ENDIF (NOT WINDOWS)


# Main build details.

ADD_SUBDIRECTORY (
./GameRunTimeLib
)
ADD_SUBDIRECTORY (
./GameGUILib
)
ADD_SUBDIRECTORY (
./VectorLib
)
ADD_SUBDIRECTORY (
./GameEntityLib
)

if(EMSCRIPTEN)
	return()
endif()

install(TARGETS GameEngine GameRunTime GameGraphics GameGUI AirUnitTypes AnimationSystems BonusTypes GameManagers GroundUnitTypes GUISystems ParticleSystems PlayAreaElements SoundSystems WeaponTypes EntityEditor FormationEditor ScenarioEditor DESTINATION share/frikingshark/Bin/Release)
install(DIRECTORY Demo/Resources/Models/ DESTINATION share/frikingshark/Resources/Models/ FILES_MATCHING PATTERN "*.gbs")
install(DIRECTORY Demo/Resources/Models/ DESTINATION share/frikingshark/Resources/Models/ FILES_MATCHING PATTERN "*.gcm")
install(DIRECTORY Demo/Resources/Sounds/ DESTINATION share/frikingshark/Resources/Sounds/ FILES_MATCHING PATTERN "*.ogg")
install(DIRECTORY Demo/Resources/Textures/ DESTINATION share/frikingshark/Resources/Textures/ FILES_MATCHING PATTERN "*.png")
install(DIRECTORY Demo/Resources/Scripts/ DESTINATION share/frikingshark/Resources/Scripts/ FILES_MATCHING PATTERN "*.cfg")
install(DIRECTORY Demo/Resources/Shaders/ DESTINATION share/frikingshark/Resources/Shaders/ FILES_MATCHING PATTERN "*.c")
install(DIRECTORY Demo/Resources/GUI/ DESTINATION share/frikingshark/Resources/GUI/ FILES_MATCHING PATTERN "*.cfg")
install(DIRECTORY Demo/Resources/GUI/ DESTINATION share/frikingshark/Resources/GUI/ FILES_MATCHING PATTERN "*.png")
install(DIRECTORY Demo/Resources/ScenarioEditor/ DESTINATION share/frikingshark/Resources/ScenarioEditor/ FILES_MATCHING PATTERN "*.cfg")
install(DIRECTORY Demo/Resources/ScenarioEditor/ DESTINATION share/frikingshark/Resources/ScenarioEditor/ FILES_MATCHING PATTERN "*.png")
install(DIRECTORY Demo/Resources/FormationEditor/ DESTINATION share/frikingshark/Resources/FormationEditor/ FILES_MATCHING PATTERN "*.cfg")
install(DIRECTORY Demo/Resources/FormationEditor/ DESTINATION share/frikingshark/Resources/FormationEditor/ FILES_MATCHING PATTERN "*.png")
install(DIRECTORY Demo/Resources/EntityEditor/ DESTINATION share/frikingshark/Resources/EntityEditor/ FILES_MATCHING PATTERN "*.cfg")
install(DIRECTORY Demo/Resources/EntityEditor/ DESTINATION share/frikingshark/Resources/EntityEditor/ FILES_MATCHING PATTERN "*.png")
install(DIRECTORY Demo/Resources/ DESTINATION share/frikingshark/Resources/ FILES_MATCHING PATTERN "Level*.ges")
install(DIRECTORY Demo/Resources/ DESTINATION share/frikingshark/Resources/ FILES_MATCHING PATTERN "Background.ges")
install(DIRECTORY Demo/Player/ DESTINATION share/frikingshark/Player/ FILES_MATCHING PATTERN "*.cfg")
install(FILES     License.txt DESTINATION share/doc/frikingshark/ RENAME copyright)
install(FILES     Demo/Linux/frikingshark DESTINATION games PERMISSIONS OWNER_READ OWNER_EXECUTE GROUP_READ GROUP_EXECUTE)
install(FILES     Demo/Linux/frikingshark.xpm DESTINATION share/pixmaps/)
install(FILES     Demo/Linux/frikingshark.desktop DESTINATION share/applications/)
install(FILES     Demo/Linux/menu DESTINATION share/menu/ RENAME frikingshark )

include (InstallRequiredSystemLibraries)
set (CPACK_RESOURCE_FILE_LICENSE "${CMAKE_CURRENT_SOURCE_DIR}/License.txt")
set (CPACK_PACKAGE_VERSION_MAJOR "1")
set (CPACK_PACKAGE_VERSION_MINOR "0")
set (CPACK_PACKAGE_CONTACT "javiermartingarcia@gmail.com")
set (CPACK_PACKAGE_INSTALL_DIRECTORY "frikingshark")
set (CPACK_GENERATOR "DEB")
include (CPack)
