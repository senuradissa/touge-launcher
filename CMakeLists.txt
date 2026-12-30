cmake_minimum_required(VERSION 3.16)
project(touge_launcher C)

add_executable(touge_launcher
    src/main.c src/ui.c src/touge.c src/shelf.c src/history.c
    src/backdrop.c src/gfx.c src/icons.c src/downhill.c src/games.c src/disc.c src/launch.c src/usb.c)
target_compile_options(touge_launcher PRIVATE -O2 -Wall -Wextra)
target_link_libraries(touge_launcher PRIVATE
    intrafont png z m
    pspsystemctrl_user pspkubridge pspusb pspusbstor pspgum pspgu pspge pspdisplay pspctrl psppower psprtc)
create_pbp_file(TARGET touge_launcher TITLE "Touge Launcher" ICON_PATH ${CMAKE_SOURCE_DIR}/ICON0.PNG BUILD_PRX)
