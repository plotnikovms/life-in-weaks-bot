(() => {
    const YEARS = 80;
    const MONTHS_PER_YEAR = 12;
    const YEARS_PER_BLOCK = 20;
    const TOTAL_MONTHS = YEARS * MONTHS_PER_YEAR;

    const tg = window.Telegram?.WebApp;

    if (tg) {
        tg.ready();
        tg.expand();

        if (typeof tg.requestFullscreen === "function") {
            try {
                tg.requestFullscreen();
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

    function wholeMonthsBetween(from, to) {
        let months =
            (to.getFullYear() - from.getFullYear()) * 12 +
            (to.getMonth() - from.getMonth());

        if (to.getDate() < from.getDate()) {
            --months;
        }

        return Math.max(0, months);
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

    function createMonthHeader() {
        const names = [
            "J", "F", "M", "A",
            "M", "J", "J", "A",
            "S", "O", "N", "D"
        ];

        const header =
            document.createElement("div");

        header.className =
            "block-month-header";

        const empty =
            document.createElement("span");

        header.appendChild(empty);

        for (const name of names) {
            const item =
                document.createElement("span");

            item.textContent = name;

            header.appendChild(item);
        }

        return header;
    }

    function createBlock(
        firstYear,
        livedMonths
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
            createMonthHeader()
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
                let month = 0;
                month < MONTHS_PER_YEAR;
                ++month
            ) {
                const absoluteMonth =
                    year * MONTHS_PER_YEAR +
                    month;

                const cell =
                    document.createElement("div");

                cell.className =
                    "month-cell";

                if (
                    absoluteMonth <
                    livedMonths
                ) {
                    cell.classList.add(
                        "lived"
                    );
                }

                if (
                    absoluteMonth ===
                        livedMonths &&
                    livedMonths <
                        TOTAL_MONTHS
                ) {
                    cell.classList.add(
                        "current"
                    );
                }

                cell.title =
                    `Age ${year}, month ${month + 1}`;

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
        Math.min(
            wholeMonthsBetween(
                birthday,
                now
            ),
            TOTAL_MONTHS
        );

    const leftMonths =
        Math.max(
            0,
            TOTAL_MONTHS -
                livedMonths
        );

    document.getElementById(
        "age"
    ).textContent =
        formatAge(livedMonths);

    document.getElementById(
        "lived-count"
    ).textContent =
        `${livedMonths} mo`;

    document.getElementById(
        "left-count"
    ).textContent =
        `${leftMonths} mo`;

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
                livedMonths
            )
        );
    }
})();
