CXX := clang++
CXXFLAGS := -std=c++20 -stdlib=libc++ -Wall -Wextra -Wpedantic
SOURCES := analytics.cpp bot.cpp config.cpp date_utils.cpp message_tone.cpp mini_app.cpp repository.cpp share_message.cpp weekly_notifier.cpp
HEADERS := analytics.hpp config.hpp date_utils.hpp message_tone.hpp mini_app.hpp repository.hpp share_message.hpp user.hpp weekly_notifier.hpp

INCLUDES := \
	-I/usr/local/include \
	-I/opt/homebrew/include \
	-I/opt/homebrew/opt/freetype/include/freetype2

LIB_DIRS := \
	-L/usr/local/lib \
	-L/opt/homebrew/lib \
	-L/opt/homebrew/opt/freetype/lib

LIBS := \
	-lTgBot \
	-lsqlite3 \
	-lpng \
	-lfreetype \
	-lssl \
	-lcrypto \
	-pthread

.PHONY: all run test clean

all: bot

bot: $(SOURCES) $(HEADERS)
	$(CXX) $(SOURCES) $(CXXFLAGS) $(INCLUDES) $(LIB_DIRS) $(LIBS) -o bot

run: bot
	./bot

test: date_utils_test repository_test
	./date_utils_test
	./repository_test

date_utils_test: date_utils_test.cpp date_utils.cpp date_utils.hpp
	$(CXX) date_utils_test.cpp date_utils.cpp $(CXXFLAGS) -o date_utils_test

repository_test: repository_test.cpp repository.cpp repository.hpp user.hpp
	$(CXX) repository_test.cpp repository.cpp message_tone.cpp \
		$(CXXFLAGS) -lsqlite3 -o repository_test

clean:
	rm -f bot date_utils_test repository_test
