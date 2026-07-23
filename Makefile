CXX := clang++
CXXFLAGS := -std=c++20 -stdlib=libc++ -Wall -Wextra -Wpedantic

INCLUDES := \
	-I/usr/local/include \
	-I/opt/homebrew/include

LIB_DIRS := \
	-L/usr/local/lib \
	-L/opt/homebrew/lib

LIBS := \
	-lTgBot \
	-lsqlite3 \
	-lssl \
	-lcrypto \
	-pthread

.PHONY: all run clean

all: bot

bot: bot.cpp
	$(CXX) bot.cpp $(CXXFLAGS) $(INCLUDES) $(LIB_DIRS) $(LIBS) -o bot

run: bot
	./bot

clean:
	rm -f bot
