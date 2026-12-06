CXX = g++
CXXFLAGS = -std=c++17 -Wall -Wextra -O2

bidfilter: bidfilter.cpp
	$(CXX) $(CXXFLAGS) -o bidfilter bidfilter.cpp

test: bidfilter
	./test.sh

clean:
	rm -f bidfilter

.PHONY: test clean
