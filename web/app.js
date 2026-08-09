(() => {
    const YEARS = 80;
    const WEEKS_PER_YEAR = 52;
    const YEARS_PER_BLOCK = 20;
    const TOTAL_WEEKS = YEARS * WEEKS_PER_YEAR;
    const MILLISECONDS_PER_WEEK = 7 * 24 * 60 * 60 * 1000;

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
        const shareMessageId = params.get("share_id");

        if (!userId || !botUsername || !/^\d+$/.test(String(userId)) ||
            !/^[A-Za-z0-9_]+$/.test(botUsername)) {
            return null;
        }

        return {
            userId: String(userId),
            botUsername,
            shareMessageId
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

    function setupSharing() {
        const button = document.getElementById("share-button");
        const status = document.getElementById("share-status");
        const shareContext = getShareContext();

        if (!shareContext) {
            button.hidden = true;
            return;
        }

        button.addEventListener("click", () => {
            if (shareContext.shareMessageId && typeof tg?.shareMessage === "function") {
                tg.shareMessage(shareContext.shareMessageId, sent => {
                    status.textContent = sent
                        ? "Shared successfully"
                        : "Sharing was cancelled";
                });
                return;
            }

            const link = `https://t.me/${shareContext.botUsername}?start=share_${shareContext.userId}`;
            const telegramShare = "https://t.me/share/url?" +
                new URLSearchParams({
                    url: link,
                    text: "See what your life looks like"
                });
            if (tg?.openTelegramLink) {
                tg.openTelegramLink(telegramShare);
            } else {
                window.open(telegramShare, "_blank", "noopener");
            }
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

    setupSharing();
})();
