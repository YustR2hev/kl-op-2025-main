CXX = g++
CXXFLAGS = -std=c++17 -Wall -Wextra -Werror -pthread
TARGET = kl-op-2025-main
SRC = main.cpp

all: $(TARGET)

$(TARGET): $(SRC)
	$(CXX) $(CXXFLAGS) $(SRC) -o $(TARGET)

clean:
	rm -f $(TARGET)

.PHONY: all clean
