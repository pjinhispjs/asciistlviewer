CXX = g++
CXXFLAGS = -std=c++17 -Wall -Wextra
TARGET = stl_viewer
SRC = stl_viewer.cc
PREFIX ?= /usr/local
BINDIR ?= $(PREFIX)/bin

.PHONY: all clean test

all: $(TARGET)

$(TARGET): $(SRC)
	$(CXX) $(CXXFLAGS) $(SRC) -o $(TARGET)

clean:
	rm -f $(TARGET)

install: $(TARGET)
	mkdir -p $(BINDIR)
	cp $(TARGET) $(BINDIR)
	chmod +x $(BINDIR)/$(TARGET)

Sphericon.stl:
	wget https://upload.wikimedia.org/wikipedia/commons/b/b1/Sphericon.stl

Utah_teapot_(solid).stl:
	wget https://upload.wikimedia.org/wikipedia/commons/9/93/Utah_teapot_%28solid%29.stl

3DBenchy.stl:
	wget https://raw.githubusercontent.com/CreativeTools/3DBenchy/refs/heads/master/Single-part/3DBenchy.stl

test: all Sphericon.stl Utah_teapot_(solid).stl 3DBenchy.stl
	@echo "--- Running test with Sphericon.stl (ASCII) (Verbose) ---"
	./$(TARGET) -v Sphericon.stl || true
	@echo ""
	@echo "--- Running test with Utah_teapot_(solid).stl (Binary) (Verbose) ---"
	./$(TARGET) -v "Utah_teapot_(solid).stl" || true
	@echo ""
	@echo "--- Running test with 3DBenchy.stl (Binary) (Verbose) ---"
	./$(TARGET) -v 3DBenchy.stl || true
	@echo ""
	@echo "--- Running test with Sphericon.stl (ASCII) (Color) ---"
	./$(TARGET) -c Sphericon.stl || true
	@echo ""
	@echo "--- Running test with Utah_teapot_(solid).stl (Binary) (Color) ---"
	./$(TARGET) -c "Utah_teapot_(solid).stl" || true
	@echo ""
	@echo "--- Running test with 3DBenchy.stl (Binary) (Color) ---"
	./$(TARGET) -c 3DBenchy.stl || true
	@echo ""
	@echo "--- Running test with 3DBenchy.stl (Binary) (Custom Cam: Front) ---"
	./$(TARGET) -ry 0 -rx 0 3DBenchy.stl || true
	@echo ""
	@echo "--- Running test with 3DBenchy.stl (Binary) (Custom Cam: Top) ---"
	./$(TARGET) -rx 90 3DBenchy.stl || true
	@echo ""
	@echo "--- Running test with 3DBenchy.stl (Binary) (Custom Cam: Side) ---"
	./$(TARGET) -ry 90 3DBenchy.stl || true
	@echo ""
	@echo "--- Running test with 3DBenchy.stl (Binary) (Custom Cam: Rotated Color) ---"
	./$(TARGET) -c -rx 15 -ry 120 3DBenchy.stl || true
	@echo ""
	# To test interactive mode manually (press 'q' or 'Esc' to quit):
	# ./$(TARGET) -i -c 3DBenchy.stl
	@echo "Tests complete. Check output above."
