INCLUDE_DIR = ../bgfx/include/
INCLUDE_DIR_2 = ../bx/include/
LINK_DIR = ../bgfx/.build/linux64_gcc/bin/

main : main.cpp
	g++ main.cpp -o main.o -I$(INCLUDE_DIR) -I$(INCLUDE_DIR_2) -L$(LINK_DIR) -lbgfxDebug -lbimgDebug -lbxDebug -lglfw
