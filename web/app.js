(() => {
    const YEARS = 80;
    const WEEKS_PER_YEAR = 52;
    const YEARS_PER_BLOCK = 20;
    const TOTAL_WEEKS = YEARS * WEEKS_PER_YEAR;
    const MILLISECONDS_PER_WEEK = 7 * 24 * 60 * 60 * 1000;
    const TOTAL_MONTHS = YEARS * 12;

    const tg = window.Telegram?.WebApp;

    if (tg) {
        tg.ready();
        tg.expand();

        if (
            tg.isFullscreen &&
            typeof tg.exitFullscreen === "function"
        ) {
            try {
                tg.exitFullscreen();
            } catch (_) {
            }
        }
    }

    function parseBirthday() {
        const params = new URLSearchParams(window.location.search);
        const value = params.get("birthday");

        if (!value) {
            return null;
        }

        const match =
            /^(\d{4})-(\d{2})-(\d{2})$/.exec(value);

        if (!match) {
            return null;
        }

        const year = Number(match[1]);
        const month = Number(match[2]);
        const day = Number(match[3]);

        const date = new Date(
            year,
            month - 1,
            day
        );

        if (
            date.getFullYear() !== year ||
            date.getMonth() !== month - 1 ||
            date.getDate() !== day
        ) {
            return null;
        }

        return date;
    }

    function getShareContext() {
        const params = new URLSearchParams(window.location.search);
        const userId = params.get("user_id") || tg?.initDataUnsafe?.user?.id;
        const botUsername = params.get("bot");

        if (!userId || !botUsername || !/^\d+$/.test(String(userId)) ||
            !/^[A-Za-z0-9_]+$/.test(botUsername)) {
            return null;
        }

        return {
            userId: String(userId),
            botUsername
        };
    }

    function wholeMonthsBetween(from, to) {
        let months =
            (to.getFullYear() - from.getFullYear()) * 12 +
            (to.getMonth() - from.getMonth());

        if (to.getDate() < from.getDate()) {
            --months;
        }

        return Math.max(0, months);
    }

    function birthdayInYear(birthday, year) {
        const lastDayOfMonth = new Date(
            year,
            birthday.getMonth() + 1,
            0
        ).getDate();

        return new Date(
            year,
            birthday.getMonth(),
            Math.min(birthday.getDate(), lastDayOfMonth)
        );
    }

    function calendarWeeksBetween(from, to, totalMonths) {
        const fullYears = Math.floor(totalMonths / 12);
        const lastBirthday = birthdayInYear(
            from,
            from.getFullYear() + fullYears
        );
        const fromUtc = Date.UTC(
            lastBirthday.getFullYear(),
            lastBirthday.getMonth(),
            lastBirthday.getDate()
        );
        const toUtc = Date.UTC(
            to.getFullYear(),
            to.getMonth(),
            to.getDate()
        );
        const weeksSinceBirthday = Math.min(
            WEEKS_PER_YEAR,
            Math.floor((toUtc - fromUtc) / MILLISECONDS_PER_WEEK)
        );

        return fullYears * WEEKS_PER_YEAR + weeksSinceBirthday;
    }

    function formatAge(totalMonths) {
        const years =
            Math.floor(totalMonths / 12);

        const months =
            totalMonths % 12;

        return `${years}y ${months}m`;
    }

    function showError(text) {
        const error =
            document.getElementById("error");

        error.hidden = false;
        error.textContent = text;
    }

    function roundedRect(context, x, y, width, height, radius) {
        context.beginPath();
        if (typeof context.roundRect === "function") {
            context.roundRect(x, y, width, height, radius);
        } else {
            context.rect(x, y, width, height);
        }
    }

    function cardText(style, livedMonths) {
        if (style === "soft") {
            return "Вот как выглядит моя жизнь в месяцах.";
        }
        if (style === "hard") {
            return `${livedMonths} месяцев уже не вернуть.`;
        }
        return `${livedMonths} / ${TOTAL_MONTHS}`;
    }

    function createShareCard(style, livedMonths) {
        const canvas = document.createElement("canvas");
        canvas.width = 1080;
        canvas.height = 1350;
        const context = canvas.getContext("2d");
        const accent = getComputedStyle(document.documentElement)
            .getPropertyValue("--accent").trim() || "#26c6b7";

        const gradient = context.createRadialGradient(540, 0, 40, 540, 250, 900);
        gradient.addColorStop(0, "#17384a");
        gradient.addColorStop(1, "#07131d");
        context.fillStyle = gradient;
        context.fillRect(0, 0, canvas.width, canvas.height);

        context.fillStyle = accent;
        context.font = "700 30px system-ui, sans-serif";
        context.letterSpacing = "5px";
        context.fillText("LIFE IN WEEKS", 80, 100);

        context.fillStyle = "#f4f8fb";
        context.font = style === "minimal"
            ? "750 112px system-ui, sans-serif"
            : "700 62px system-ui, sans-serif";
        const headline = cardText(style, livedMonths);
        context.fillText(headline, 80, 220, 920);

        context.fillStyle = "#8fa7b6";
        context.font = "400 28px system-ui, sans-serif";
        context.fillText("Каждый квадрат — один месяц", 80, 280);

        const columns = 32;
        const cell = 20;
        const gap = 8;
        const gridWidth = columns * cell + (columns - 1) * gap;
        const startX = (canvas.width - gridWidth) / 2;
        const startY = 345;

        for (let month = 0; month < TOTAL_MONTHS; ++month) {
            const x = startX + (month % columns) * (cell + gap);
            const y = startY + Math.floor(month / columns) * (cell + gap);
            roundedRect(context, x, y, cell, cell, 6);
            if (month < livedMonths) {
                context.fillStyle = accent;
                context.fill();
            } else {
                context.strokeStyle = "#536a79";
                context.lineWidth = 2;
                context.stroke();
            }
        }

        context.fillStyle = "#f4f8fb";
        context.font = "650 34px system-ui, sans-serif";
        context.fillText("А как выглядит твоя жизнь?", 80, 1240);
        context.fillStyle = "#8fa7b6";
        context.font = "500 26px system-ui, sans-serif";
        context.fillText("Life in Weeks · Telegram Mini App", 80, 1290);
        return canvas;
    }

    function canvasToBlob(canvas) {
        return new Promise((resolve, reject) => {
            canvas.toBlob(
                blob => blob ? resolve(blob) : reject(new Error("PNG generation failed")),
                "image/png"
            );
        });
    }

    async function shareCard(style, livedMonths, shareContext) {
        const status = document.getElementById("share-status");
        status.textContent = "Готовлю карточку…";
        const canvas = createShareCard(style, livedMonths);
        const blob = await canvasToBlob(canvas);
        const file = new File([blob], "life-in-weeks.png", {type: "image/png"});
        const link = `https://t.me/${shareContext.botUsername}?start=share_${shareContext.userId}`;
        const text = `${cardText(style, livedMonths)}\n\nПосмотри свою жизнь: ${link}`;

        if (navigator.share && (!navigator.canShare || navigator.canShare({files: [file]}))) {
            try {
                await navigator.share({files: [file], text, title: "Life in Weeks"});
                status.textContent = "Карточка готова к отправке.";
                return;
            } catch (error) {
                if (error?.name === "AbortError") {
                    status.textContent = "Отправка отменена.";
                    return;
                }
            }
        }

        const downloadUrl = URL.createObjectURL(blob);
        const anchor = document.createElement("a");
        anchor.href = downloadUrl;
        anchor.download = "life-in-weeks.png";
        anchor.click();
        setTimeout(() => URL.revokeObjectURL(downloadUrl), 1000);

        const telegramShare = "https://t.me/share/url?" + new URLSearchParams({url: link, text: cardText(style, livedMonths)});
        if (tg?.openTelegramLink) {
            tg.openTelegramLink(telegramShare);
        } else {
            window.open(telegramShare, "_blank", "noopener");
        }
        status.textContent = "Картинка сохранена — прикрепи её к сообщению со ссылкой.";
    }

    function setupSharing(livedMonths) {
        const button = document.getElementById("share-button");
        const dialog = document.getElementById("share-dialog");
        const shareContext = getShareContext();

        document.getElementById("hard-preview").textContent =
            `${livedMonths} месяцев уже не вернуть.`;
        document.getElementById("minimal-preview").textContent =
            `${livedMonths} / ${TOTAL_MONTHS}`;

        if (!shareContext) {
            button.hidden = true;
            return;
        }

        button.addEventListener("click", () => dialog.showModal());
        dialog.addEventListener("click", event => {
            if (event.target === dialog) {
                dialog.close();
            }
        });
        dialog.querySelectorAll("[data-share-style]").forEach(option => {
            option.addEventListener("click", async () => {
                dialog.querySelectorAll("button").forEach(item => item.disabled = true);
                try {
                    await shareCard(option.dataset.shareStyle, livedMonths, shareContext);
                } catch (_) {
                    document.getElementById("share-status").textContent =
                        "Не получилось создать карточку. Попробуй ещё раз.";
                } finally {
                    dialog.querySelectorAll("button").forEach(item => item.disabled = false);
                }
            });
        });
    }

    function createWeekHeader() {
        const header =
            document.createElement("div");

        header.className =
            "block-week-header";

        const empty =
            document.createElement("span");

        header.appendChild(empty);

        for (let week = 1; week <= WEEKS_PER_YEAR; ++week) {
            const item =
                document.createElement("span");

            if (week === 1 || week % 5 === 0) {
                item.textContent = String(week);
            }

            header.appendChild(item);
        }

        return header;
    }

    function createBlock(
        firstYear,
        livedWeeks
    ) {
        const block =
            document.createElement("section");

        block.className = "life-block";

        const title =
            document.createElement("h2");

        title.className = "block-title";

        title.textContent =
            `${firstYear}–${firstYear + YEARS_PER_BLOCK} years`;

        block.appendChild(title);

        block.appendChild(
            createWeekHeader()
        );

        const grid =
            document.createElement("div");

        grid.className = "block-grid";

        for (
            let year = firstYear;
            year < firstYear + YEARS_PER_BLOCK;
            ++year
        ) {
            const label =
                document.createElement("div");

            label.className =
                "year-label";

            label.textContent =
                String(year);

            grid.appendChild(label);

            for (
                let week = 0;
                week < WEEKS_PER_YEAR;
                ++week
            ) {
                const absoluteWeek =
                    year * WEEKS_PER_YEAR +
                    week;

                const cell =
                    document.createElement("div");

                cell.className =
                    "week-cell";

                if (
                    absoluteWeek <
                    livedWeeks
                ) {
                    cell.classList.add(
                        "lived"
                    );
                }

                if (
                    absoluteWeek ===
                        livedWeeks &&
                    livedWeeks <
                        TOTAL_WEEKS
                ) {
                    cell.classList.add(
                        "current"
                    );
                }

                cell.title =
                    `Age ${year}, week ${week + 1}`;

                grid.appendChild(cell);
            }
        }

        block.appendChild(grid);

        if (
            firstYear +
                YEARS_PER_BLOCK ===
            YEARS
        ) {
            const endpoint =
                document.createElement("div");

            endpoint.className =
                "block-endpoint";

            endpoint.textContent = "80";

            block.appendChild(endpoint);
        }

        return block;
    }

    const birthday =
        parseBirthday();

    if (!birthday) {
        showError(
            "Birthday is missing or invalid. Open this Mini App from the bot."
        );

        return;
    }

    const now = new Date();

    const livedMonths =
        wholeMonthsBetween(birthday, now);

    const livedWeeks =
        Math.min(
            calendarWeeksBetween(birthday, now, livedMonths),
            TOTAL_WEEKS
        );

    const leftWeeks =
        Math.max(
            0,
            TOTAL_WEEKS - livedWeeks
        );

    document.getElementById(
        "age"
    ).textContent =
        formatAge(livedMonths);

    document.getElementById(
        "lived-count"
    ).textContent =
        `${livedWeeks} wk`;

    document.getElementById(
        "left-count"
    ).textContent =
        `${leftWeeks} wk`;

    const calendar =
        document.getElementById(
            "calendar"
        );

    for (
        let firstYear = 0;
        firstYear < YEARS;
        firstYear += YEARS_PER_BLOCK
    ) {
        calendar.appendChild(
            createBlock(
                firstYear,
                livedWeeks
            )
        );
    }

    setupSharing(Math.min(livedMonths, TOTAL_MONTHS));
})();
