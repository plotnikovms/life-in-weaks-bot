# Life Calendar Telegram Mini App

C++ Telegram bot + static Telegram Mini App.

The bot asks for a birth date, stores it in SQLite, and sends an inline
`web_app` button. Telegram opens the Mini App inside the client. A user can
generate a personal PNG card in the Mini App and share it with a referral link.

## Structure

```text
.
├── bot.cpp               # entry point and Telegram handlers
├── date_utils.cpp/.hpp   # birth date parsing and formatting
├── mini_app.cpp/.hpp     # Mini App button and message
├── message_tone.cpp/.hpp # notification tone settings
├── repository.cpp/.hpp   # SQLite persistence
├── user.hpp              # domain model
├── weekly_notifier.*     # weekly reminders
├── Makefile
├── users.db              # created automatically
├── web/
│   ├── index.html
│   ├── style.css
│   └── app.js
└── .github/workflows/
    └── pages.yml
```

## 1. Build the bot on Apple Silicon macOS

Dependencies already used by this project:

- tgbot-cpp installed under `/usr/local`
- Boost / OpenSSL under Homebrew
- SQLite
- libpng and FreeType

Build:

```bash
make
```

Equivalent command:

```bash
clang++ analytics.cpp bot.cpp config.cpp date_utils.cpp message_tone.cpp mini_app.cpp \
  repository.cpp share_message.cpp weekly_notifier.cpp \
  -std=c++20 \
  -stdlib=libc++ \
  -I/usr/local/include \
  -I/opt/homebrew/include \
  -I/opt/homebrew/opt/freetype/include/freetype2 \
  -L/usr/local/lib \
  -L/opt/homebrew/lib \
  -L/opt/homebrew/opt/freetype/lib \
  -lTgBot \
  -lsqlite3 \
  -lpng \
  -lfreetype \
  -lssl \
  -lcrypto \
  -pthread \
  -o bot
```

## 2. Deploy the Mini App

Push this repository to GitHub.

In the repository:

1. Open **Settings → Pages**.
2. Set **Source** to **GitHub Actions**.
3. Push to `main`.

The included workflow deploys the `web/` directory.

After deployment the URL will look similar to:

```text
https://<github-user>.github.io/<repository>/
```

Telegram Web Apps require an HTTPS URL.

## 3. Run

Copy the local configuration template and fill in the values:

```bash
cp .env.example .env
```

```dotenv
BOT_TOKEN=123456:ABC...
MINI_APP_URL=https://<github-user>.github.io/<repository>/
SHARE_STORAGE_CHAT_ID=-1001234567890
ADMIN_USER_ID=123456789
```

Then start the bot:

```bash

./bot
```

The trailing slash in `MINI_APP_URL` is fine.

## 4. Telegram flow

```text
/start
  ↓
bot asks DD.MM.YYYY
  ↓
birthday is validated and stored in users.db
  ↓
bot sends "Open life calendar"
  ↓
Telegram opens the Mini App
  ↓
bot sends one reminder whenever another full week has passed
```

Use `/change_birthday` to replace a saved birth date. The bot validates the new
date, updates the weekly reminder state, and immediately sends the refreshed
Mini App visualization.

Use `/tone` to choose calm, motivational, or humorous weekly reminders. Use
`/delete_me` to permanently delete the saved birthday and notification settings
after confirming the action with an inline button.

Use `/help` to see all available commands. The same commands are published to
Telegram and appear in the bot's `/` command menu.

Use `/test_notification` to preview a dedicated sample for the currently
selected tone. It does not reveal the regular message pool or change the saved
notification state. Real reminders select a random message for that tone.

## Private analytics

The Telegram account configured by `ADMIN_USER_ID` has access to hidden admin
commands that are not published in `/help` or the command menu:

- `/stats` — totals, new and active users, tones, and referral conversions;
- `/users` — the latest 30 users with Telegram profile links;
- `/referrals` — invitation ranking;
- `/user ID` — a detailed profile for one registered user.

The database stores `username`, `first_name`, `last_name`, `created_at`, and
`last_seen_at`. Existing databases are migrated automatically. Existing users
keep all previous data; their Telegram profile and last activity are filled in
the next time they interact with the bot. Their original registration time is
left unknown because it cannot be reconstructed reliably.

For the current prototype, the bot appends the birthday, Telegram user ID, and
bot username to the Web App URL:

```text
?birthday=2006-08-22&user_id=123456789&bot=my_bot
```

This is sufficient because the birthday is only used to render a visualization.
A user can edit this value manually, so it must not be treated as authenticated
server-side identity data.

For a production version, use `Telegram.WebApp.initData`, send it to a backend,
validate the Telegram signature there, identify the user from the validated data,
and then load the birthday from SQLite.

## Mini App behavior

The Mini App:

- calls `Telegram.WebApp.ready()`;
- expands the Telegram webview;
- requests fullscreen when the client supports it;
- uses Telegram theme CSS variables;
- renders 80 × 52 weeks;
- marks lived weeks with the Telegram accent color;
- highlights the current week;
- shows age, lived weeks, and weeks left to 80.

## Sharing

The **Share my calendar** button uses Telegram's native `shareMessage` flow. It
opens a Telegram chat picker and sends one prepared message containing the
Life in Weeks image, the user's age in years and months, a referral link, and a
button for creating a new calendar. It does not open the operating system's
file-sharing dialog or require a share extension.

The C++ bot renders the user's actual 80 × 52 week grid with libpng, silently
uploads it to the private channel configured by `SHARE_STORAGE_CHAT_ID`, gets a
reusable Telegram `file_id`, and immediately deletes the technical channel
post. It then creates a prepared message through the Bot API method
`savePreparedInlineMessage`. Both the production and test bots must be channel
administrators. Older Telegram clients fall back to sharing the referral link
without an image.

Only private messages are treated as bot commands or birthday input. Posts in
the storage channel and other group/channel messages are ignored.

Referral links use this format:

```text
https://t.me/<bot>?start=share_<user_id>
```

After the invited person completes registration, the referrer's ID is stored
in the nullable `users.referred_by` column. Existing databases are migrated
automatically. For example, referral totals can be inspected with:

```sql
select referred_by, count(*)
from users
where referred_by is not null
group by referred_by;
```

## Weekly reminders

The bot checks for completed weeks every five minutes while it is running and
sends due reminders after 06:00 UTC (09:00 Moscow time). The last notified week
is stored in SQLite, so restarts do not produce duplicate messages. When an
older database is migrated, existing users are initialized silently and receive
their first reminder when the next week ends.

## Telegram API notes

The inline button uses `InlineKeyboardButton.webApp` and `WebAppInfo.url`.
The URL must use HTTPS.

The Mini App loads Telegram's official JS bridge:

```html
<script src="https://telegram.org/js/telegram-web-app.js?63"></script>
```
