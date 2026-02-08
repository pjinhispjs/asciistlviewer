CXX = g++
CXXFLAGS = -std=c++17 -Wall -Wextra
TARGET = stl_viewer
SRC = stl_viewer.cc

.PHONY: all clean test

all: $(TARGET)

$(TARGET): $(SRC)
	$(CXX) $(CXXFLAGS) $(SRC) -o $(TARGET)

clean:
	rm -f $(TARGET)

test: all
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
	@echo "Tests complete. Check output above."
