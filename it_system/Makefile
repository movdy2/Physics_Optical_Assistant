CXX      := g++
CXXFLAGS := -Wall -Wextra -std=c++17 -O2
TARGET   := it_support
SRCS     := main.cpp Simulation.cpp UnitTests.cpp Ticket.cpp Technician.cpp \
            BusyList.cpp ConfigList.cpp Locations.cpp
HDRS     := $(wildcard *.h)

all: $(TARGET)

$(TARGET): $(SRCS) $(HDRS)
	$(CXX) $(CXXFLAGS) -o $(TARGET) $(SRCS)

test: $(TARGET)
	./$(TARGET) -t
	bash tests/run_tests.sh

clean:
	rm -f $(TARGET)

.PHONY: all test clean
