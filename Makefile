CXX = g++
CXXFLAGS = -std=c++17 -Wall -g

TARGET = main
OBJS = main.o

$(TARGET): $(OBJS)
	$(CXX) $(OBJS) -o $(TARGET)

main.o: main.cpp
	$(CXX) $(CXXFLAGS) -c main.cpp

clean:
	rm -f $(OBJS) $(TARGET)
