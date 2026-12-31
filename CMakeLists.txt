cmake_minimum_required(VERSION 3.16)
project(touge_launcher C ASM)

add_executable(touge_launcher
    src/main.c src/ui.c src/touge.c src/shelf.c src/history.c
    src/backdrop.c src/gfx.c src/icons.c src/downhill.c src/games.c src/disc.c src/launch.c src/usb.c
    src/sound.c src/music.c src/music_tab.c src/video.c src/codec.c src/speed.c src/playtime.c src/sdk395.S)
target_compile_options(touge_launcher PRIVATE $<$<COMPILE_LANGUAGE:C>:-O2 -Wall -Wextra>)
target_link_libraries(touge_launcher PRIVATE
    intrafont png z m pspaudio pspmp3 pspmpeg pspatrac3
    pspsystemctrl_user pspkubridge pspusb pspusbstor pspgum pspgu pspge pspdisplay pspctrl psppower psprtc)
create_pbp_file(TARGET touge_launcher TITLE "Touge Launcher" ICON_PATH ${CMAKE_SOURCE_DIR}/ICON0.PNG BUILD_PRX)
