all: test_dsp
	./test_dsp

test_dsp: test_dsp.cpp ../src/dsp/clee_dsp.hpp ../src/dsp/clee_zeit.hpp ../src/dsp/clee_werk.hpp ../src/dsp/clee_klang.hpp ../src/dsp/clee_bruecke.hpp
	$(CXX) -std=c++11 -O2 -Wall -Wextra -o $@ test_dsp.cpp

clean:
	rm -f test_dsp
