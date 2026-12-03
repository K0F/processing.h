main: static
	gcc pde2c.c -o pde2c
	./pde2c sketch.pde > sketch.c
	gcc sketch.c -o sketch -O2 $(shell ./pdedeps --includes) $(shell ./pdedeps --libs)

# Static dependencies for the IDE's Export (self-contained binary) feature.
# Same artifacts CMake's ExternalProject produces: build/static/...
static: static-raylib static-freetype
static-raylib:
	cmake -S third_party/raylib -B build/static/raylib \
		-DBUILD_SHARED_LIBS=OFF -DCMAKE_BUILD_TYPE=Release \
		-DBUILD_EXAMPLES=OFF -DGLFW_BUILD_WAYLAND=OFF \
		-DCMAKE_C_FLAGS="-fPIC"
	cmake --build build/static/raylib
static-freetype:
	cmake -S third_party/freetype -B build/static/freetype \
		-DBUILD_SHARED_LIBS=OFF -DCMAKE_BUILD_TYPE=Release \
		-DCMAKE_C_FLAGS="-fPIC" -DFT_DISABLE_HARFBUZZ=TRUE \
		-DFT_DISABLE_BROTLI=TRUE -DFT_DISABLE_BZIP2=TRUE \
		-DFT_DISABLE_PNG=TRUE -DFT_DISABLE_ZLIB=TRUE
	cmake --build build/static/freetype

pdeide: static
	PROCESSING_BACKEND=raylib gcc pdeide.c platform.c editor.c tinyfiledialogs.c -o pdeide -O2 \
		$(shell PROCESSING_BACKEND=raylib ./pdedeps --includes) -DX11 $(shell PROCESSING_BACKEND=raylib ./pdedeps --libs)

test:
	gcc pde2c.c -o pde2c
	./pde2c sketch.pde > sketch.c
	gcc sketch.c -c -o /dev/null $(shell ./pdedeps --includes)
	gcc sketch.c -c -o /dev/null $(shell PROCESSING_BACKEND=raylib ./pdedeps --includes)
	gcc tests/test_editor.c editor.c -o tests/test_editor -I. -Wall -Wextra \
		-lm && ./tests/test_editor
	gcc tests/test_math.c -o tests/test_math -I. $(shell ./pdedeps --includes) \
		$(shell ./pdedeps --libs) && ./tests/test_math
	gcc tests/test_libraries_data.c -I. -Wall -Wextra -o tests/test_libraries_data && ./tests/test_libraries_data
	gcc tests/test_libraries_media.c -I. $(shell ./pdedeps --includes) -Wall -Wextra $(shell ./pdedeps --libs) -o tests/test_libraries_media && ./tests/test_libraries_media

clean:
	rm -f pdeide sketch tests/test_editor tests/test_math tests/test_libraries_data tests/test_libraries_media *.o *.gch
