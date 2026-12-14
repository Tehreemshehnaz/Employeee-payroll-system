# PayBloom (C++ backend)

This is the original PayBloom project rebuilt with a C++ backend instead of PHP.
Same pages, same routes, same validation rules, same demo account, same
SQLite storage — only the server-side language changed.

## What changed vs. the PHP version

| PHP original              | C++ version                                           |
|----------------------------|--------------------------------------------------------|
| Apache/Nginx + PHP runtime | Its own HTTP server (`cpp-httplib`)                    |
| `$_SESSION` (PHP sessions) | HttpOnly `PBSESSID` cookie + in-memory session map     |
| `password_hash()` (bcrypt) | PBKDF2-HMAC-SHA256 (100,000 iterations) via OpenSSL    |
| PDO + SQLite               | `sqlite3` C API, same `users` table, same demo account |
| `.php` includes/templates  | `.html` templates in `templates/` + a tiny `{{VAR}}` renderer |

Routes are identical: `/`, `/index.php`, `/login.php`, `/signup.php`,
`/dashboard.php`, `/logout.php`, `/forgot-password.php`, `/style.css`.
The dashboard's employee/attendance/payroll data is unchanged — it was
already pure client-side JS/localStorage in the original project (see the
comment "Data is temporary, change it from employee tab"), so no backend
work was needed there.

Demo login: **demo@paybloom.com** / **demo1234**

## Build

Requires: `g++` (C++17), `cmake`, `libsqlite3-dev`, `libssl-dev`.

```bash
mkdir build && cd build
cmake .. -DCMAKE_BUILD_TYPE=Release
make -j2
```

## Run

From the project root (so it can find `templates/`, `public/` and create `data/`):

```bash
./build/paybloom 8080
```

Then open http://localhost:8080 in a browser.

The server also reads a `PORT` environment variable if set (falls back to a
CLI argument, then 8080) — this is what lets it work unmodified on hosts like
Railway or Render, which assign their own port.

## Deploying on Railway (or any Docker host)

A `Dockerfile` is included and has been built and run end-to-end already
(login/signup/dashboard all verified working inside the container).

1. Push this folder to a GitHub repository.
2. On [railway.app](https://railway.app), create a new project → **Deploy from GitHub repo** → pick the repo.
3. Railway detects the `Dockerfile` automatically, builds it, and starts the container — no extra configuration needed.
4. Once deployed, Railway gives a public `*.up.railway.app` URL. To use your own domain, go to the service's **Settings → Networking → Custom Domain**, add your domain, and create the CNAME record it shows you at your domain registrar.

Note: the SQLite database lives inside the container's filesystem, which is
not persistent across redeploys on Railway by default. For real users'
accounts to survive a redeploy, attach a Railway **Volume** mounted at
`/app/data`.

## Project layout

```
include/httplib.h   single-header HTTP server library (yhirose/cpp-httplib, MIT)
src/main.cpp         routes — one per original .php file
src/db.hpp           SQLite user table (was db.php)
src/auth.hpp         session cookie handling (was PHP $_SESSION)
src/password.hpp     password hashing (was password_hash/password_verify)
src/render.hpp       {{VAR}} / {{#SECTION}} template renderer (was PHP includes)
templates/           HTML templates extracted from the original .php files
public/style.css     unchanged CSS file
data/app.sqlite      created at first run (same schema as the PHP version)
Dockerfile           multi-stage build for Railway/Render/any Docker host
```
