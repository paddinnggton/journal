# Paddinnggton Notes — Journal & Tasks Web App (C11 + SQLite3)

A modern, Evernote-inspired **Journal** and **Tasks** web application powered by a native **C11 HTTP server** and **SQLite3**, with **individual user accounts**, **private-by-default notebooks**, **opt-in entry sharing**, and toggleable **Light / Dark themes**.

## Features

- **Individual Accounts & Privacy**
  - Each user registers and signs in with their own username and password (salted 20,000-round SHA-256 hashing + `HttpOnly` session cookies in pure C11).
  - All journal entries, drafts, and tasks are **private to your account by default**.
  - **Opt-In Sharing**: In the Journal editor, toggle any entry from **Private** to **Shared** (shared with all accounts or specific `@username`s). Drafts always stay private.
  - **Shared with Me**: A dedicated read-only Evernote-style split-pane view to browse entries other users have explicitly chosen to share with you, filterable by author.
- **Evernote-Style Journal**
  - 3-pane desktop layout (Charcoal Sidebar + Notes Snippet List + Full-Height Document Editor) that adapts smoothly to tablet drawers and mobile drill-down views.
  - Supports **Log Entry** (`Ctrl + Enter`), **Save Draft**, 7 color-coded moods, 1–5 **Energy** scale, entry date, pinning, cycling writing prompts, collapsible note details (highlight/gratitude, weather, location, `#tags`), and local unsaved-draft recovery.
- **Tasks (To-Do)**
  - Priority pills (`High`, `Normal`, `Low`), categories, due dates (`Overdue` / `Due Today` badges), notes, inline editing, daily progress bar, Evernote underline filter tabs (`All`, `Active`, `Today`, `Upcoming`, `High Priority`, `Completed`), sorting, and distinct Active vs. Completed styling.

## Build & Run Locally

```powershell
cd "$HOME\Documents\journal"
mingw32-make clean
mingw32-make
.\build\journal_todo.exe
```

Open [http://127.0.0.1:8080](http://127.0.0.1:8080) and create your account (the first account created automatically adopts any pre-existing local entries/tasks).

## Deploy Online (24/7 Access on Phone & for Friends)

### Fly.io (Persistent SQLite volume included)
```powershell
iwr https://fly.io/install.ps1 -useb | iex
fly auth signup
cd "$HOME\Documents\journal"
fly launch --copy-config --no-deploy
fly volumes create daybook_data --size 1 --region sin
fly deploy
```

## REST API

- `GET /api/health` — Server health check
- `GET /api/auth/me` — Check current signed-in session
- `POST /api/auth/register` — Create account (`username`, `display_name`, `password`)
- `POST /api/auth/login` — Sign in (`username`, `password`)
- `POST /api/auth/logout` — Sign out
- `GET /api/users` — List other registered accounts for opt-in sharing
- `GET /api/journal` — List your own private & shared journal entries
- `GET /api/journal/shared` — List read-only entries other users explicitly shared with you
- `POST /api/journal` — Create a journal entry or draft (`is_shared`, `shared_with`, etc.)
- `PUT /api/journal/:id` — Update your own journal entry
- `PATCH /api/journal/:id` — Toggle `pinned`, `status`, `is_shared`, or `shared_with`
- `DELETE /api/journal/:id` — Delete your own journal entry
- `GET / POST / PATCH / DELETE /api/todos` — Manage your private tasks
