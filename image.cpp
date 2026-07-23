#include <cairo/cairo.h>

#include <chrono>
#include <cstddef>
#include <filesystem>
#include <string>

void GenerateLifeImage(std::chrono::sys_days birthday, std::size_t user_id) {
    constexpr int kYears = 80;
    constexpr int kMonthsPerYear = 12;
    constexpr int kTotalMonths = kYears * kMonthsPerYear;

    constexpr int kYearsPerBlock = 20;
    constexpr int kBlocksPerRow = 2;

    constexpr int kCellSize = 42;
    constexpr int kGap = 8;

    constexpr int kGridX = 180;
    constexpr int kGridY = 320;

    constexpr int kBlockGapX = 170;
    constexpr int kBlockGapY = 150;

    constexpr int kBlockWidth =
        kYearsPerBlock * kCellSize +
        (kYearsPerBlock - 1) * kGap;

    constexpr int kBlockHeight =
        kMonthsPerYear * kCellSize +
        (kMonthsPerYear - 1) * kGap;

    constexpr int kWidth =
        kGridX +
        2 * kBlockWidth +
        kBlockGapX +
        140;

    constexpr int kHeight =
        kGridY +
        2 * kBlockHeight +
        kBlockGapY +
        170;

    const auto today =
        std::chrono::floor<std::chrono::days>(
            std::chrono::system_clock::now()
        );

    const auto birth_ymd =
        std::chrono::year_month_day{birthday};

    const auto today_ymd =
        std::chrono::year_month_day{today};

    int lived_months =
        (int(today_ymd.year()) - int(birth_ymd.year())) * 12 +
        (unsigned(today_ymd.month()) - unsigned(birth_ymd.month()));

    if (unsigned(today_ymd.day()) < unsigned(birth_ymd.day())) {
        --lived_months;
    }

    if (lived_months < 0) {
        lived_months = 0;
    }

    if (lived_months > kTotalMonths) {
        lived_months = kTotalMonths;
    }

    cairo_surface_t* surface =
        cairo_image_surface_create(
            CAIRO_FORMAT_ARGB32,
            kWidth,
            kHeight
        );

    cairo_t* cr = cairo_create(surface);

    // Background.
    cairo_set_source_rgb(cr, 0.025, 0.065, 0.10);
    cairo_paint(cr);

    // Title.
    cairo_select_font_face(
        cr,
        "Arial",
        CAIRO_FONT_SLANT_NORMAL,
        CAIRO_FONT_WEIGHT_BOLD
    );

    cairo_set_font_size(cr, 64);
    cairo_set_source_rgb(cr, 0.95, 0.97, 0.98);

    cairo_move_to(cr, kGridX, 90);
    cairo_show_text(cr, "Life in months");

    // Subtitle.
    cairo_select_font_face(
        cr,
        "Arial",
        CAIRO_FONT_SLANT_NORMAL,
        CAIRO_FONT_WEIGHT_NORMAL
    );

    cairo_set_font_size(cr, 30);
    cairo_set_source_rgb(cr, 0.80, 0.83, 0.86);

    cairo_move_to(cr, kGridX, 140);
    cairo_show_text(cr, "80 years = 960 months");

    // Legend.
    constexpr int kLegendY = 200;
    constexpr int kLegendSize = 28;

    cairo_set_source_rgb(cr, 0.10, 0.75, 0.70);
    cairo_rectangle(
        cr,
        kGridX,
        kLegendY,
        kLegendSize,
        kLegendSize
    );
    cairo_fill(cr);

    cairo_set_font_size(cr, 26);
    cairo_set_source_rgb(cr, 0.92, 0.94, 0.96);

    cairo_move_to(
        cr,
        kGridX + 42,
        kLegendY + 25
    );
    cairo_show_text(cr, "Lived");

    cairo_set_source_rgb(cr, 0.35, 0.42, 0.48);
    cairo_set_line_width(cr, 2.5);

    cairo_rectangle(
        cr,
        kGridX + 175,
        kLegendY,
        kLegendSize,
        kLegendSize
    );
    cairo_stroke(cr);

    cairo_set_source_rgb(cr, 0.92, 0.94, 0.96);

    cairo_move_to(
        cr,
        kGridX + 217,
        kLegendY + 25
    );
    cairo_show_text(cr, "Left");

    static constexpr const char* kMonthNames[kMonthsPerYear] = {
        "Jan", "Feb", "Mar", "Apr",
        "May", "Jun", "Jul", "Aug",
        "Sep", "Oct", "Nov", "Dec"
    };

    // Blocks.
    for (int block = 0; block < 4; ++block) {
        const int block_row = block / kBlocksPerRow;
        const int block_col = block % kBlocksPerRow;

        const int block_x =
            kGridX +
            block_col * (kBlockWidth + kBlockGapX);

        const int block_y =
            kGridY +
            block_row * (kBlockHeight + kBlockGapY);

        const int first_year =
            block * kYearsPerBlock;

        const int last_year =
            first_year + kYearsPerBlock - 1;

        // Block title.
        cairo_set_font_size(cr, 28);
        cairo_set_source_rgb(cr, 0.92, 0.94, 0.96);

        const std::string range =
            std::to_string(first_year) +
            "-" +
            std::to_string(last_year);

        cairo_move_to(
            cr,
            block_x,
            block_y - 65
        );

        cairo_show_text(
            cr,
            range.c_str()
        );

        // Year labels.
        cairo_set_font_size(cr, 18);
        cairo_set_source_rgb(cr, 0.60, 0.68, 0.73);

        for (int local_year = 0;
             local_year < kYearsPerBlock;
             ++local_year) {

            if (local_year % 5 != 0) {
                continue;
            }

            const int actual_year =
                first_year + local_year;

            const double x =
                block_x +
                local_year * (kCellSize + kGap) +
                kCellSize / 2.0;

            const std::string label =
                std::to_string(actual_year);

            cairo_text_extents_t extents;

            cairo_text_extents(
                cr,
                label.c_str(),
                &extents
            );

            cairo_move_to(
                cr,
                x - extents.width / 2.0,
                block_y - 22
            );

            cairo_show_text(
                cr,
                label.c_str()
            );
        }

        // Month labels.
        cairo_set_font_size(cr, 18);
        cairo_set_source_rgb(cr, 0.10, 0.75, 0.70);

        for (int month = 0;
             month < kMonthsPerYear;
             ++month) {

            const double y =
                block_y +
                month * (kCellSize + kGap);

            cairo_text_extents_t extents;

            cairo_text_extents(
                cr,
                kMonthNames[month],
                &extents
            );

            cairo_move_to(
                cr,
                block_x - 25 - extents.width,
                y + kCellSize - 8
            );

            cairo_show_text(
                cr,
                kMonthNames[month]
            );
        }

        // Grid.
        for (int local_year = 0;
             local_year < kYearsPerBlock;
             ++local_year) {

            const int actual_year =
                first_year + local_year;

            for (int month = 0;
                 month < kMonthsPerYear;
                 ++month) {

                const int absolute_month =
                    actual_year * kMonthsPerYear +
                    month;

                const double x =
                    block_x +
                    local_year * (kCellSize + kGap);

                const double y =
                    block_y +
                    month * (kCellSize + kGap);

                cairo_rectangle(
                    cr,
                    x,
                    y,
                    kCellSize,
                    kCellSize
                );

                if (absolute_month < lived_months) {
                    cairo_set_source_rgb(
                        cr,
                        0.10,
                        0.75,
                        0.70
                    );

                    cairo_fill(cr);
                } else {
                    cairo_set_source_rgb(
                        cr,
                        0.30,
                        0.37,
                        0.43
                    );

                    cairo_set_line_width(cr, 2.5);
                    cairo_stroke(cr);
                }
            }
        }
    }

    // Bottom caption.
    constexpr const char* kCaption =
        "1 square = 1 month";

    cairo_set_font_size(cr, 28);
    cairo_set_source_rgb(cr, 0.10, 0.75, 0.70);

    cairo_text_extents_t extents;
    cairo_text_extents(
        cr,
        kCaption,
        &extents
    );

    cairo_move_to(
        cr,
        (kWidth - extents.width) / 2.0,
        kHeight - 70
    );

    cairo_show_text(
        cr,
        kCaption
    );

    std::filesystem::create_directories("images");

    const std::string filename =
        "images/" +
        std::to_string(user_id) +
        ".png";

    cairo_surface_write_to_png(
        surface,
        filename.c_str()
    );

    cairo_destroy(cr);
    cairo_surface_destroy(surface);
}
