cmake_minimum_required(VERSION 3.16)
project(touge_launcher C)

add_executable(touge_launcher src/main.c src/games.c src/disc.c src/launch.c)
target_compile_options(touge_launcher PRIVATE -O2 -Wall -Wextra)
target_link_libraries(touge_launcher PRIVATE pspsystemctrl_user z pspdebug pspdisplay pspctrl psppower pspge)
create_pbp_file(TARGET touge_launcher TITLE "Touge Launcher" BUILD_PRX)
