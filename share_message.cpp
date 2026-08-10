#include "share_message.hpp"

#include "date_utils.hpp"

#include <boost/property_tree/json_parser.hpp>
#include <boost/property_tree/ptree.hpp>
#include <ft2build.h>
#include FT_FREETYPE_H
#include <png.h>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <memory>
#include <mutex>
#include <sstream>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>

namespace {

constexpr int kYears = 80;
constexpr int kWeeksPerYear = 52;
constexpr int kTotalWeeks = kYears * kWeeksPerYear;
constexpr int kImageWidth = 1080;
constexpr int kImageHeight = 1920;

struct ShareCacheEntry {
    std::chrono::sys_days birthday;
    std::int64_t lived_week;
    std::string photo_file_id;
    std::string prepared_message_id;
    std::chrono::system_clock::time_point expires_at;
};

std::unordered_map<std::int64_t, ShareCacheEntry> share_cache;
std::mutex share_cache_mutex;

struct Color {
    std::uint8_t red;
    std::uint8_t green;
    std::uint8_t blue;
    std::uint8_t alpha = 255;
};

class Image {
  public:
    Image()
        : pixels_(kImageWidth * kImageHeight * 4) {
        for (int y = 0; y < kImageHeight; ++y) {
            const double progress = static_cast<double>(y) / kImageHeight;
            FillRect(
                0,
                y,
                kImageWidth,
                1,
                Color{
                    .red = static_cast<std::uint8_t>(15 - 8 * progress),
                    .green = static_cast<std::uint8_t>(39 - 20 * progress),
                    .blue = static_cast<std::uint8_t>(54 - 25 * progress)
                }
            );
        }
    }

    void FillRect(int x, int y, int width, int height, Color color) {
        const int left = std::clamp(x, 0, kImageWidth);
        const int top = std::clamp(y, 0, kImageHeight);
        const int right = std::clamp(x + width, 0, kImageWidth);
        const int bottom = std::clamp(y + height, 0, kImageHeight);
        for (int row = top; row < bottom; ++row) {
            for (int column = left; column < right; ++column) {
                const std::size_t offset =
                    static_cast<std::size_t>(row * kImageWidth + column) * 4;
                pixels_[offset] = color.red;
                pixels_[offset + 1] = color.green;
                pixels_[offset + 2] = color.blue;
                pixels_[offset + 3] = color.alpha;
            }
        }
    }

    void StrokeRect(
        int x,
        int y,
        int width,
        int height,
        int thickness,
        Color color
    ) {
        FillRect(x, y, width, thickness, color);
        FillRect(x, y + height - thickness, width, thickness, color);
        FillRect(x, y, thickness, height, color);
        FillRect(x + width - thickness, y, thickness, height, color);
    }

    void BlendPixel(int x, int y, Color color, std::uint8_t coverage) {
        if (x < 0 || x >= kImageWidth || y < 0 || y >= kImageHeight) {
            return;
        }
        const std::size_t offset =
            static_cast<std::size_t>(y * kImageWidth + x) * 4;
        const int alpha = static_cast<int>(coverage);
        const int inverse = 255 - alpha;
        pixels_[offset] = static_cast<std::uint8_t>(
            (color.red * alpha + pixels_[offset] * inverse) / 255
        );
        pixels_[offset + 1] = static_cast<std::uint8_t>(
            (color.green * alpha + pixels_[offset + 1] * inverse) / 255
        );
        pixels_[offset + 2] = static_cast<std::uint8_t>(
            (color.blue * alpha + pixels_[offset + 2] * inverse) / 255
        );
    }

    const std::vector<std::uint8_t>& Pixels() const {
        return pixels_;
    }

  private:
    std::vector<std::uint8_t> pixels_;
};

class FontRenderer {
  public:
    FontRenderer() {
        if (FT_Init_FreeType(&library_) != 0) {
            throw std::runtime_error("Could not initialize FreeType");
        }

        const std::vector<std::string> candidates{
            "/System/Library/Fonts/SFNS.ttf",
            "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
            "/usr/share/fonts/truetype/liberation2/LiberationSans-Regular.ttf",
            "/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf"
        };
        for (const auto& path : candidates) {
            if (std::filesystem::exists(path) &&
                FT_New_Face(library_, path.c_str(), 0, &face_) == 0) {
                break;
            }
        }
        if (face_ == nullptr) {
            FT_Done_FreeType(library_);
            library_ = nullptr;
            throw std::runtime_error("No supported system font found");
        }
    }

    ~FontRenderer() {
        if (face_ != nullptr) {
            FT_Done_Face(face_);
        }
        if (library_ != nullptr) {
            FT_Done_FreeType(library_);
        }
    }

    FontRenderer(const FontRenderer&) = delete;
    FontRenderer& operator=(const FontRenderer&) = delete;

    void Draw(
        Image& image,
        int x,
        int baseline,
        const std::string& text,
        int pixel_size,
        Color color
    ) {
        if (FT_Set_Pixel_Sizes(face_, 0, pixel_size) != 0) {
            throw std::runtime_error("Could not set font size");
        }

        int cursor = x;
        for (unsigned char character : text) {
            if (FT_Load_Char(face_, character, FT_LOAD_RENDER) != 0) {
                continue;
            }
            const FT_GlyphSlot glyph = face_->glyph;
            const FT_Bitmap& bitmap = glyph->bitmap;
            const int left = cursor + glyph->bitmap_left;
            const int top = baseline - glyph->bitmap_top;
            for (unsigned int row = 0; row < bitmap.rows; ++row) {
                for (unsigned int column = 0; column < bitmap.width; ++column) {
                    image.BlendPixel(
                        left + static_cast<int>(column),
                        top + static_cast<int>(row),
                        color,
                        bitmap.buffer[row * bitmap.pitch + column]
                    );
                }
            }
            cursor += static_cast<int>(glyph->advance.x >> 6);
        }
    }

  private:
    FT_Library library_ = nullptr;
    FT_Face face_ = nullptr;
};

void WritePngData(png_structp png, png_bytep data, png_size_t size) {
    auto* output = static_cast<std::string*>(png_get_io_ptr(png));
    output->append(reinterpret_cast<const char*>(data), size);
}

void FlushPngData(png_structp) {
}

std::string EncodePng(const Image& image) {
    png_structp png = png_create_write_struct(
        PNG_LIBPNG_VER_STRING,
        nullptr,
        nullptr,
        nullptr
    );
    if (png == nullptr) {
        throw std::runtime_error("png_create_write_struct failed");
    }
    png_infop info = png_create_info_struct(png);
    if (info == nullptr) {
        png_destroy_write_struct(&png, nullptr);
        throw std::runtime_error("png_create_info_struct failed");
    }
    if (setjmp(png_jmpbuf(png)) != 0) {
        png_destroy_write_struct(&png, &info);
        throw std::runtime_error("PNG encoding failed");
    }

    std::string output;
    png_set_write_fn(png, &output, WritePngData, FlushPngData);
    png_set_IHDR(
        png,
        info,
        kImageWidth,
        kImageHeight,
        8,
        PNG_COLOR_TYPE_RGBA,
        PNG_INTERLACE_NONE,
        PNG_COMPRESSION_TYPE_DEFAULT,
        PNG_FILTER_TYPE_DEFAULT
    );
    png_write_info(png, info);

    std::vector<png_bytep> rows(kImageHeight);
    const auto& pixels = image.Pixels();
    for (int row = 0; row < kImageHeight; ++row) {
        rows[row] = const_cast<png_bytep>(
            pixels.data() + static_cast<std::size_t>(row * kImageWidth * 4)
        );
    }
    png_write_image(png, rows.data());
    png_write_end(png, info);
    png_destroy_write_struct(&png, &info);
    return output;
}

Image RenderCalendar(std::int64_t lived_weeks, int lived_months) {
    Image image;
    FontRenderer font;
    constexpr Color accent{38, 198, 183};
    constexpr Color text{243, 247, 250};
    constexpr Color hint{82, 105, 119};
    constexpr Color panel{13, 27, 39};

    font.Draw(image, 70, 132, "Life in weeks", 76, text);
    const std::string age = std::to_string(lived_months / 12) + "Y " +
        std::to_string(lived_months % 12) + "M";
    font.Draw(image, 70, 218, age, 58, accent);
    font.Draw(image, 70, 274, "One square = one week", 30, hint);

    constexpr int block_width = 960;
    constexpr int block_height = 340;
    constexpr int cell = 13;
    constexpr int horizontal_step = 17;
    constexpr int vertical_step = 15;
    constexpr int padding_x = 40;
    constexpr int padding_y = 40;

    for (int block = 0; block < 4; ++block) {
        const int block_x = 60;
        const int block_y = 310 + block * 380;
        image.FillRect(block_x, block_y, block_width, block_height, panel);
        image.StrokeRect(block_x, block_y, block_width, block_height, 2, hint);
        font.Draw(
            image,
            block_x + 20,
            block_y + 31,
            std::to_string(block * 20) + "-" + std::to_string((block + 1) * 20),
            24,
            hint
        );

        for (int local_year = 0; local_year < 20; ++local_year) {
            const int year = block * 20 + local_year;
            for (int week = 0; week < kWeeksPerYear; ++week) {
                const std::int64_t absolute_week =
                    static_cast<std::int64_t>(year) * kWeeksPerYear + week;
                const int x = block_x + padding_x + week * horizontal_step;
                const int y = block_y + padding_y + local_year * vertical_step;
                if (absolute_week < lived_weeks) {
                    image.FillRect(x, y, cell, cell, accent);
                } else {
                    image.StrokeRect(x, y, cell, cell, 1, hint);
                }
                if (absolute_week == lived_weeks && lived_weeks < kTotalWeeks) {
                    image.StrokeRect(x - 1, y - 1, cell + 2, cell + 2, 1, text);
                }
            }
        }
    }

    font.Draw(image, 70, 1870, "What about you?", 48, text);
    return image;
}

int WholeMonthsBetween(
    std::chrono::sys_days from,
    std::chrono::sys_days to
) {
    const std::chrono::year_month_day birthday{from};
    const std::chrono::year_month_day current{to};
    int months =
        (int(current.year()) - int(birthday.year())) * 12 +
        (int(unsigned(current.month())) - int(unsigned(birthday.month())));
    if (current.day() < birthday.day()) {
        --months;
    }
    return std::max(0, months);
}

std::string AgeText(int total_months) {
    const int years = total_months / 12;
    const int months = total_months % 12;
    return std::to_string(years) +
        (years == 1 ? " year" : " years") + " and " +
        std::to_string(months) + (months == 1 ? " month" : " months") +
        ".";
}

std::string BuildResult(
    std::int64_t user_id,
    std::chrono::sys_days birthday,
    const std::string& photo_file_id,
    const std::string& bot_username
) {
    const auto today = std::chrono::floor<std::chrono::days>(
        std::chrono::system_clock::now()
    );
    const std::string referral_url =
        "https://t.me/" + bot_username + "?start=share_" +
        std::to_string(user_id);
    const std::string caption = AgeText(WholeMonthsBetween(birthday, today));

    boost::property_tree::ptree result;
    result.put("type", "photo");
    result.put("id", "life-in-weeks");
    result.put("photo_file_id", photo_file_id);
    result.put("caption", caption);

    boost::property_tree::ptree button;
    button.put("text", "Create my calendar");
    button.put("url", referral_url);
    boost::property_tree::ptree row;
    row.push_back({"", button});
    boost::property_tree::ptree keyboard;
    keyboard.push_back({"", row});
    boost::property_tree::ptree markup;
    markup.add_child("inline_keyboard", keyboard);
    result.add_child("reply_markup", markup);

    std::ostringstream output;
    boost::property_tree::write_json(output, result, false);
    return output.str();
}

std::string UploadCalendar(
    const TgBot::Bot& bot,
    std::int64_t storage_chat_id,
    std::chrono::sys_days birthday
) {
    const auto today = std::chrono::floor<std::chrono::days>(
        std::chrono::system_clock::now()
    );
    const int lived_months = std::min(
        WholeMonthsBetween(birthday, today),
        kYears * 12
    );
    const std::int64_t lived_weeks = std::min<std::int64_t>(
        WholeWeeksBetween(birthday, today),
        kTotalWeeks
    );
    const std::string png = EncodePng(RenderCalendar(
        lived_weeks,
        lived_months
    ));
    auto file = std::make_shared<TgBot::InputFile>();
    file->data = png;
    file->mimeType = "image/png";
    file->fileName = "life-in-weeks.png";

    const auto message = bot.getApi().sendPhoto(
        storage_chat_id,
        file,
        "",
        nullptr,
        nullptr,
        "",
        true
    );
    if (!message || message->photo.empty()) {
        throw std::runtime_error("Telegram did not return a photo file_id");
    }
    const std::string file_id = message->photo.back()->fileId;
    try {
        bot.getApi().deleteMessage(storage_chat_id, message->messageId);
    } catch (const std::exception& exception) {
        std::cerr
            << "Could not delete technical share image: "
            << exception.what()
            << '\n';
    }
    return file_id;
}

}  // namespace

std::optional<std::string> PrepareShareMessage(
    const TgBot::Bot& bot,
    std::int64_t user_id,
    std::chrono::sys_days birthday,
    std::int64_t storage_chat_id,
    const std::string& bot_username
) {
    const std::lock_guard lock{share_cache_mutex};
    try {
        const auto now = std::chrono::system_clock::now();
        const auto today = std::chrono::floor<std::chrono::days>(now);
        const std::int64_t lived_week = WholeWeeksBetween(birthday, today);
        auto cached = share_cache.find(user_id);
        const bool same_calendar =
            cached != share_cache.end() &&
            cached->second.birthday == birthday &&
            cached->second.lived_week == lived_week;
        if (same_calendar &&
            cached->second.expires_at > now + std::chrono::minutes{5}) {
            return cached->second.prepared_message_id;
        }

        const std::string photo_file_id = same_calendar
            ? cached->second.photo_file_id
            : UploadCalendar(bot, storage_chat_id, birthday);
        const TgBot::Url url{
            "https://api.telegram.org/bot" + bot.getToken() +
            "/savePreparedInlineMessage"
        };
        const std::vector<TgBot::HttpReqArg> arguments{
            {"user_id", user_id},
            {"result", BuildResult(
                user_id,
                birthday,
                photo_file_id,
                bot_username
            )},
            {"allow_user_chats", "true"},
            {"allow_bot_chats", "true"},
            {"allow_group_chats", "true"},
            {"allow_channel_chats", "true"}
        };
        const std::string response = bot.getApi()._httpClient.makeRequest(
            url,
            arguments
        );
        std::istringstream input{response};
        boost::property_tree::ptree json;
        boost::property_tree::read_json(input, json);
        if (!json.get<bool>("ok", false)) {
            std::cerr << "savePreparedInlineMessage failed: " << response << '\n';
            return std::nullopt;
        }
        const std::string prepared_message_id =
            json.get<std::string>("result.id");
        const std::time_t expiration = json.get<std::time_t>(
            "result.expiration_date"
        );
        share_cache.insert_or_assign(
            user_id,
            ShareCacheEntry{
                .birthday = birthday,
                .lived_week = lived_week,
                .photo_file_id = photo_file_id,
                .prepared_message_id = prepared_message_id,
                .expires_at = std::chrono::system_clock::from_time_t(expiration)
            }
        );
        return prepared_message_id;
    } catch (const std::exception& exception) {
        std::cerr
            << "Could not prepare share message: "
            << exception.what()
            << '\n';
        return std::nullopt;
    }
}
