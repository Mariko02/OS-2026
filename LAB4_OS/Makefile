.PHONY: all clean

all:
	g++ -std=c++17 -fPIC -shared bubble.cpp -o libbubble.so -lm
	g++ -std=c++17 -fPIC -shared hoare.cpp -o libhoare.so -lm
	g++ -std=c++17 linked.cpp commands.cpp -L. -lbubble -Wl,-rpath,'$$ORIGIN' -o program1
	g++ -std=c++17 runtime.cpp commands.cpp -ldl -o program2

clean:
	rm -f libbubble.so libhoare.so program1 program2
