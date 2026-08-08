CXX := clang++
CXXFLAGS := -std=c++20 -stdlib=libc++ -Wall -Wextra -Wpedantic
SOURCES := bot.cpp date_utils.cpp mini_app.cpp repository.cpp
HEADERS := date_utils.hpp mini_app.hpp repository.hpp user.hpp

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

bot: $(SOURCES) $(HEADERS)
	$(CXX) $(SOURCES) $(CXXFLAGS) $(INCLUDES) $(LIB_DIRS) $(LIBS) -o bot

run: bot
	./bot

clean:
	rm -f bot
