TARGET=rubic
SRC := $(wildcard *.cpp)
OBJS := $(patsubst %.cpp,%.o, $(SRC))

all:$(TARGET)

FLAGS=-Wall -O2

%.o : %.cpp
	g++ $(FLAGS) -c $< -o $@
$(TARGET) : $(OBJS)
	g++	$(OBJS) -lGL -lGLU -lglfw -lGLEW -o $(TARGET)
clean:
	rm $(TARGET) *.o -f
