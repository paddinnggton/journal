(() => {
  const PROMPTS = [
    "What quietly gave you energy or peace today?",
    "What is one small detail from today worth remembering a year from now?",
    "What has been sitting on your mind that you can set down on paper?",
    "What went better than expected today, and why?",
    "If today had a pace and a texture, how would you describe it?",
    "What are you grateful for right now, even in a small way?",
    "What is one intention you want to carry into tomorrow?",
  ];

  const LOCAL_DRAFT_KEY = "daybook_unsaved_composer_v2";
  const THEME_KEY = "daybook_theme";

  const SUN_SVG = `<svg width="16" height="16" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><circle cx="12" cy="12" r="4"></circle><line x1="12" y1="2" x2="12" y2="4"></line><line x1="12" y1="20" x2="12" y2="22"></line><line x1="4.93" y1="4.93" x2="6.34" y2="6.34"></line><line x1="17.66" y1="17.66" x2="19.07" y2="19.07"></line><line x1="2" y1="12" x2="4" y2="12"></line><line x1="20" y1="12" x2="22" y2="12"></line><line x1="4.93" y1="19.07" x2="6.34" y2="17.66"></line><line x1="17.66" y1="6.34" x2="19.07" y2="4.93"></line></svg>`;
  const MOON_SVG = `<svg width="15" height="15" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><path d="M21 12.79A9 9 0 1 1 11.21 3 7 7 0 0 0 21 12.79z"></path></svg>`;

  function todayIso() {
    const now = new Date();
    const y = now.getFullYear();
    const m = String(now.getMonth() + 1).padStart(2, "0");
    const d = String(now.getDate()).padStart(2, "0");
    return `${y}-${m}-${d}`;
  }

  const state = {
    user: null,
    authMode: "login",
    otherUsers: [],

    section: "journal",
    entries: [],
    sharedEntries: [],
    selectedSharedId: null,
    sharedAuthorFilter: "",
    todos: [],
    trashEntries: [],
    trashTodos: [],
    legacySettings: {
      legacy_enabled: false,
      legacy_contact_username: "",
      legacy_note: "",
      granted_to_me: [],
    },
    activeLegacyArchive: null,
    searchQuery: "",

    journalFilter: "all",
    journalMoodFilter: "",
    journalTagFilter: "",
    selectedMood: "Calm",
    selectedEnergy: 3,
    composerPinned: false,
    composerShared: false,
    editingEntryId: null,
    editingWasDraft: false,
    contextOpen: false,
    promptIndex: -1,

    todoFilter: "all",
    todoCategoryFilter: "",
    todoSort: "smart",
    todoPriority: "normal",
    todoNoteOpen: false,
    editingTodoId: null,
  };

  const els = {
    authScreen: document.getElementById("auth-screen"),
    authThemeToggle: document.getElementById("auth-theme-toggle"),
    authTabs: Array.from(document.querySelectorAll("[data-auth-mode]")),
    authForm: document.getElementById("auth-form"),
    authError: document.getElementById("auth-error"),
    authSuccess: document.getElementById("auth-success"),
    authUsername: document.getElementById("auth-username"),
    authDisplayWrap: document.getElementById("auth-display-wrap"),
    authDisplayName: document.getElementById("auth-display-name"),
    authRecoveryWrap: document.getElementById("auth-recovery-wrap"),
    authRecoveryKey: document.getElementById("auth-recovery-key"),
    authPasswordLabel: document.getElementById("auth-password-label"),
    authPassword: document.getElementById("auth-password"),
    authSubmit: document.getElementById("auth-submit"),

    recoveryModal: document.getElementById("recovery-modal"),
    recoveryKeyDisplay: document.getElementById("recovery-key-display"),
    recoveryCopyBtn: document.getElementById("recovery-copy-btn"),
    recoveryDoneBtn: document.getElementById("recovery-done-btn"),

    workspace: document.getElementById("workspace"),
    sidebar: document.getElementById("sidebar"),
    sidebarBackdrop: document.getElementById("sidebar-backdrop"),
    mobileMenuBtn: document.getElementById("mobile-menu-btn"),
    sidebarCloseBtn: document.getElementById("sidebar-close-btn"),
    brandLink: document.getElementById("brand-link"),
    mobileBrandLink: document.getElementById("mobile-brand-link"),
    mobileNewBtn: document.getElementById("mobile-new-btn"),
    mobileNewLabel: document.getElementById("mobile-new-label"),
    mobileThemeToggle: document.getElementById("mobile-theme-toggle"),
    sidebarDate: document.getElementById("sidebar-date"),

    accountAvatar: document.getElementById("account-avatar"),
    accountName: document.getElementById("account-name"),
    accountHandle: document.getElementById("account-handle"),
    logoutBtn: document.getElementById("logout-btn"),

    globalSearch: document.getElementById("global-search"),
    newNoteCta: document.getElementById("new-note-cta"),
    newTaskCta: document.getElementById("new-task-cta"),
    paneNewNoteBtn: document.getElementById("pane-new-note-btn"),

    navTabs: Array.from(document.querySelectorAll(".nav-tab")),
    shortcutBtns: Array.from(document.querySelectorAll(".shortcut-btn")),
    shortcutPinnedCount: document.getElementById("shortcut-pinned-count"),
    shortcutDraftsCount: document.getElementById("shortcut-drafts-count"),
    shortcutTodayCount: document.getElementById("shortcut-today-count"),
    sidebarTagsBlock: document.getElementById("sidebar-tags-block"),
    sidebarTagsList: document.getElementById("sidebar-tags-list"),

    themeToggle: document.getElementById("theme-toggle"),
    themeIconWrap: document.getElementById("theme-icon-wrap"),
    themeLabel: document.getElementById("theme-label"),
    serverStatus: document.getElementById("server-status"),

    sectionJournal: document.getElementById("section-journal"),
    sectionShared: document.getElementById("section-shared"),
    sectionTodo: document.getElementById("section-todo"),
    sectionTrash: document.getElementById("section-trash"),
    sectionAccount: document.getElementById("section-account"),
    journalCount: document.getElementById("journal-count"),
    sharedCount: document.getElementById("shared-count"),
    todoCount: document.getElementById("todo-count"),
    trashCount: document.getElementById("trash-count"),
    legacyGrantsCount: document.getElementById("legacy-grants-count"),
    emptyTrashBtn: document.getElementById("empty-trash-btn"),
    trashContent: document.getElementById("trash-content"),
    exportMdBtn: document.getElementById("export-md-btn"),
    exportJsonBtn: document.getElementById("export-json-btn"),
    legacyStatusPill: document.getElementById("legacy-status-pill"),
    legacyForm: document.getElementById("legacy-form"),
    legacyEnabledCheck: document.getElementById("legacy-enabled-check"),
    legacyContactInput: document.getElementById("legacy-contact-input"),
    legacyUsersDatalist: document.getElementById("legacy-users-datalist"),
    legacyNoteInput: document.getElementById("legacy-note-input"),
    legacyRevokeBtn: document.getElementById("legacy-revoke-btn"),
    legacyGrantsList: document.getElementById("legacy-grants-list"),
    legacyArchiveViewer: document.getElementById("legacy-archive-viewer"),
    todayDate: document.getElementById("today-date"),

    statLogged: document.getElementById("stat-logged"),
    statDrafts: document.getElementById("stat-drafts"),
    statStreak: document.getElementById("stat-streak"),

    journalFilterPills: Array.from(document.querySelectorAll("[data-jfilter]")),
    journalMoodFilter: document.getElementById("journal-mood-filter"),
    activeTagBar: document.getElementById("active-tag-bar"),
    activeTagClear: document.getElementById("active-tag-clear"),
    journalList: document.getElementById("journal-list"),

    mobileBackToNotes: document.getElementById("mobile-back-to-notes"),
    journalForm: document.getElementById("journal-form"),
    journalDate: document.getElementById("journal-date"),
    composerStateBadge: document.getElementById("composer-state-badge"),
    promptBtn: document.getElementById("prompt-btn"),
    promptBanner: document.getElementById("prompt-banner"),
    promptText: document.getElementById("prompt-text"),
    promptDismiss: document.getElementById("prompt-dismiss"),
    composerPinBtn: document.getElementById("composer-pin-btn"),
    pinBtnText: document.getElementById("pin-btn-text"),
    composerShareBtn: document.getElementById("composer-share-btn"),
    shareBtnText: document.getElementById("share-btn-text"),
    shareDrawer: document.getElementById("share-drawer"),
    journalSharedWith: document.getElementById("journal-shared-with"),
    shareUserChips: document.getElementById("share-user-chips"),
    editorDeleteBtn: document.getElementById("editor-delete-btn"),
    journalSaveDraft: document.getElementById("journal-save-draft"),
    journalSubmit: document.getElementById("journal-submit"),

    journalTitle: document.getElementById("journal-title"),
    journalBody: document.getElementById("journal-body"),
    moodPills: Array.from(document.querySelectorAll(".mood-pill")),
    energyDots: Array.from(document.querySelectorAll(".energy-dot")),
    energyLabel: document.getElementById("energy-label"),

    contextToggle: document.getElementById("context-toggle"),
    contextToggleText: document.getElementById("context-toggle-text"),
    contextBadgeDot: document.getElementById("context-badge-dot"),
    contextDrawer: document.getElementById("context-drawer"),
    journalGratitude: document.getElementById("journal-gratitude"),
    journalWeather: document.getElementById("journal-weather"),
    journalLocation: document.getElementById("journal-location"),
    journalTags: document.getElementById("journal-tags"),

    draftAutosaveHint: document.getElementById("draft-autosave-hint"),
    journalClear: document.getElementById("journal-clear"),
    wordCounter: document.getElementById("word-counter"),

    sharedRefreshBtn: document.getElementById("shared-refresh-btn"),
    sharedAuthorFilter: document.getElementById("shared-author-filter"),
    sharedList: document.getElementById("shared-list"),
    sharedReader: document.getElementById("shared-reader"),
    mobileBackToShared: document.getElementById("mobile-back-to-shared"),

    todoForm: document.getElementById("todo-form"),
    todoInput: document.getElementById("todo-input"),
    todoSubmit: document.getElementById("todo-submit"),
    todoCancelEdit: document.getElementById("todo-cancel-edit"),
    todoPrioPills: Array.from(document.querySelectorAll("[data-todo-prio]")),
    todoCategory: document.getElementById("todo-category"),
    todoDueDate: document.getElementById("todo-due-date"),
    todoDueToday: document.getElementById("todo-due-today"),
    todoNoteToggle: document.getElementById("todo-note-toggle"),
    todoNoteDrawer: document.getElementById("todo-note-drawer"),
    todoNotes: document.getElementById("todo-notes"),
    todoStatActive: document.getElementById("todo-stat-active"),
    todoStatToday: document.getElementById("todo-stat-today"),
    todoStatTodayBtn: document.getElementById("todo-stat-today-btn"),
    todoStatDone: document.getElementById("todo-stat-done"),
    todoStatDoneBtn: document.getElementById("todo-stat-done-btn"),
    todoSummary: document.getElementById("todo-summary"),
    todoProgressFill: document.getElementById("todo-progress-fill"),
    todoCategoryFilter: document.getElementById("todo-category-filter"),
    todoSort: document.getElementById("todo-sort"),
    todoList: document.getElementById("todo-list"),
    filterPills: Array.from(document.querySelectorAll("[data-filter]")),
    clearCompleted: document.getElementById("clear-completed"),

    toast: document.getElementById("toast"),
  };

  /* Toast */
  let toastTimer = null;
  function showToast(message) {
    els.toast.textContent = message;
    els.toast.classList.add("is-visible");
    clearTimeout(toastTimer);
    toastTimer = setTimeout(() => {
      els.toast.classList.remove("is-visible");
    }, 2400);
  }

  /* Theme */
  function applyTheme(theme) {
    const resolved = theme === "dark" ? "dark" : "light";
    document.documentElement.setAttribute("data-theme", resolved);
    const isDark = resolved === "dark";
    const icon = isDark ? SUN_SVG : MOON_SVG;
    els.themeIconWrap.innerHTML = icon;
    els.mobileThemeToggle.innerHTML = icon;
    els.authThemeToggle.innerHTML = icon;
    els.themeLabel.textContent = isDark ? "Dark Mode" : "Light Mode";
    localStorage.setItem(THEME_KEY, resolved);
  }

  function setSidebarOpen(open) {
    els.workspace.classList.toggle("is-sidebar-open", Boolean(open));
  }

  function setMobileEditorOpen(open) {
    els.sectionJournal.classList.toggle("is-mobile-editor", Boolean(open));
  }

  function setMobileSharedReaderOpen(open) {
    els.sectionShared.classList.toggle("is-mobile-editor", Boolean(open));
  }

  /* API Helper */
  async function api(url, options = {}) {
    const res = await fetch(url, {
      credentials: "same-origin",
      headers: { "Content-Type": "application/json", ...(options.headers || {}) },
      ...options,
    });
    const data = await res.json().catch(() => ({}));
    if (res.status === 401 && !url.startsWith("/api/auth/")) {
      showAuthScreen();
      throw new Error(data.error || "Please sign in");
    }
    if (!res.ok) {
      throw new Error(data.error || `Request failed (${res.status})`);
    }
    return data;
  }

  function escapeHtml(str) {
    return String(str)
      .replace(/&/g, "&amp;")
      .replace(/</g, "&lt;")
      .replace(/>/g, "&gt;")
      .replace(/"/g, "&quot;")
      .replace(/'/g, "&#39;");
  }

  function initials(name) {
    const clean = (name || "?").trim();
    const parts = clean.split(/\s+/).filter(Boolean);
    if (parts.length >= 2) return (parts[0][0] + parts[1][0]).toUpperCase();
    return clean.slice(0, 2).toUpperCase();
  }

  function moodClass(mood) {
    return `mood-${String(mood || "calm").toLowerCase().replace(/[^a-z]/g, "")}`;
  }

  function formatEntryDate(entryDate, createdAt) {
    if (entryDate && /^\d{4}-\d{2}-\d{2}$/.test(entryDate)) {
      const [y, m, d] = entryDate.split("-").map(Number);
      const dt = new Date(y, m - 1, d);
      if (entryDate === todayIso()) return "Today";
      return dt.toLocaleDateString(undefined, {
        month: "short",
        day: "numeric",
        year: y === new Date().getFullYear() ? undefined : "numeric",
      });
    }
    if (!createdAt) return "";
    const dt = new Date(createdAt);
    if (Number.isNaN(dt.getTime())) return createdAt;
    return dt.toLocaleDateString(undefined, { month: "short", day: "numeric" });
  }

  function parseTags(raw) {
    if (!raw) return [];
    return raw
      .split(",")
      .map((t) => t.trim().replace(/^#/, ""))
      .filter(Boolean);
  }

  function countWords(text) {
    const cleaned = (text || "").trim();
    if (!cleaned) return 0;
    return cleaned.split(/\s+/).length;
  }

  function autoResizeBody() {
    els.journalBody.style.height = "auto";
    els.journalBody.style.height = `${Math.max(260, els.journalBody.scrollHeight)}px`;
  }

  /* ========================================================================
     Auth Flow
     ======================================================================== */

  function setAuthMode(mode) {
    state.authMode = mode === "register" ? "register" : mode === "reset" ? "reset" : "login";
    const isReg = state.authMode === "register";
    const isReset = state.authMode === "reset";
    els.authTabs.forEach((t) => t.classList.toggle("is-active", t.dataset.authMode === state.authMode));
    els.authDisplayWrap.classList.toggle("is-hidden", !isReg);
    els.authRecoveryWrap.classList.toggle("is-hidden", !isReset);
    els.authRecoveryKey.required = isReset;
    els.authPasswordLabel.textContent = isReset ? "New Password" : "Password";
    els.authSubmit.textContent = isReg ? "Create Account" : isReset ? "Reset Password" : "Sign In";
    els.authPassword.setAttribute("autocomplete", isReg || isReset ? "new-password" : "current-password");
    els.authError.classList.add("is-hidden");
    els.authSuccess.classList.add("is-hidden");
  }

  function showRecoveryModal(key) {
    if (!key) return;
    els.recoveryKeyDisplay.textContent = key;
    els.recoveryModal.classList.remove("is-hidden");
  }

  function showAuthScreen() {
    state.user = null;
    els.workspace.classList.add("is-hidden");
    els.authScreen.classList.remove("is-hidden");
    els.authPassword.value = "";
    els.authUsername.focus();
  }

  function showWorkspace(user) {
    state.user = user;
    els.accountName.textContent = user.display_name || user.username;
    els.accountHandle.textContent = `@${user.username}`;
    els.accountAvatar.textContent = initials(user.display_name || user.username);
    els.authScreen.classList.add("is-hidden");
    els.workspace.classList.remove("is-hidden");
  }

  /* ========================================================================
     Navigation
     ======================================================================== */

  function setSection(section, pushHistory = true) {
    const target =
      section === "todo"
        ? "todo"
        : section === "shared"
        ? "shared"
        : section === "trash"
        ? "trash"
        : section === "account"
        ? "account"
        : "journal";
    state.section = target;

    els.navTabs.forEach((tab) => {
      const active = tab.dataset.section === target;
      tab.classList.toggle("is-active", active);
      tab.setAttribute("aria-selected", active ? "true" : "false");
    });

    els.sectionJournal.hidden = target !== "journal";
    els.sectionShared.hidden = target !== "shared";
    els.sectionTodo.hidden = target !== "todo";
    els.sectionTrash.hidden = target !== "trash";
    els.sectionAccount.hidden = target !== "account";
    els.mobileNewLabel.textContent = target === "todo" ? "New Task" : "New Note";

    setSidebarOpen(false);

    if (pushHistory) {
      const nextUrl =
        target === "todo"
          ? "/todo"
          : target === "shared"
          ? "/shared"
          : target === "trash"
          ? "/trash"
          : target === "account"
          ? "/account"
          : "/journal";
      if (window.location.pathname !== nextUrl) {
        window.history.pushState({ section: target }, "", nextUrl);
      }
    }
  }

  function sectionFromLocation() {
    const path = window.location.pathname.toLowerCase();
    const hash = window.location.hash.toLowerCase();
    if (path.startsWith("/todo") || hash === "#todo") return "todo";
    if (path.startsWith("/shared") || hash === "#shared") return "shared";
    if (path.startsWith("/trash") || hash === "#trash") return "trash";
    if (path.startsWith("/account") || hash === "#account") return "account";
    return "journal";
  }

  /* ========================================================================
     Journal Composer & Opt-In Sharing
     ======================================================================== */

  function setSelectedMood(mood) {
    state.selectedMood = mood || "Calm";
    els.moodPills.forEach((pill) => {
      pill.classList.toggle("is-selected", pill.dataset.mood === state.selectedMood);
    });
  }

  function setSelectedEnergy(energy) {
    const clamped = Math.min(5, Math.max(1, Number(energy) || 3));
    state.selectedEnergy = clamped;
    els.energyLabel.textContent = `${clamped}/5`;
    els.energyDots.forEach((dot) => {
      dot.classList.toggle("is-filled", Number(dot.dataset.energy) <= clamped);
    });
  }

  function setComposerPinned(pinned) {
    state.composerPinned = Boolean(pinned);
    els.composerPinBtn.classList.toggle("is-active", state.composerPinned);
    els.composerPinBtn.setAttribute("aria-pressed", state.composerPinned ? "true" : "false");
    els.pinBtnText.textContent = state.composerPinned ? "Pinned" : "Pin";
  }

  function setComposerShared(shared) {
    state.composerShared = Boolean(shared);
    els.composerShareBtn.classList.toggle("is-active", state.composerShared);
    els.composerShareBtn.setAttribute("aria-pressed", state.composerShared ? "true" : "false");
    els.shareBtnText.textContent = state.composerShared ? "Shared" : "Private";
    els.shareDrawer.classList.toggle("is-hidden", !state.composerShared);
  }

  function setContextOpen(open) {
    state.contextOpen = Boolean(open);
    els.contextDrawer.classList.toggle("is-hidden", !state.contextOpen);
    els.contextToggle.setAttribute("aria-expanded", state.contextOpen ? "true" : "false");
  }

  function renderShareUserChips() {
    if (state.otherUsers.length === 0) {
      els.shareUserChips.innerHTML = "";
      return;
    }
    els.shareUserChips.innerHTML = state.otherUsers
      .map(
        (u) =>
          `<button type="button" class="share-user-chip" data-add-share-user="${escapeHtml(u.username)}">+ ${escapeHtml(u.display_name || u.username)} (@${escapeHtml(u.username)})</button>`
      )
      .join("");
  }

  function updateComposerMetrics() {
    const words = countWords(`${els.journalTitle.value} ${els.journalBody.value}`);
    if (words >= 150) {
      const mins = Math.max(1, Math.round(words / 200));
      els.wordCounter.textContent = `${words} words · ${mins} min read`;
    } else {
      els.wordCounter.textContent = words === 1 ? "1 word" : `${words} words`;
    }

    const detailCount = [
      els.journalGratitude.value.trim(),
      els.journalWeather.value,
      els.journalLocation.value.trim(),
      els.journalTags.value.trim(),
    ].filter(Boolean).length;

    els.contextBadgeDot.classList.toggle("is-hidden", detailCount === 0);
    els.contextToggleText.textContent =
      detailCount > 0 ? `Note details (${detailCount})` : "Note details";

    const hasInput =
      els.journalTitle.value.trim() ||
      els.journalBody.value.trim() ||
      detailCount > 0;

    els.journalClear.classList.toggle("is-hidden", !hasInput && !state.editingEntryId);
  }

  function getComposerPayload(status) {
    return {
      title: els.journalTitle.value.trim(),
      body: els.journalBody.value.trim(),
      mood: state.selectedMood,
      energy: state.selectedEnergy,
      entry_date: els.journalDate.value || todayIso(),
      weather: els.journalWeather.value,
      location: els.journalLocation.value.trim(),
      tags: els.journalTags.value.trim(),
      gratitude: els.journalGratitude.value.trim(),
      status: status === "draft" ? "draft" : "published",
      pinned: state.composerPinned,
      is_shared: state.composerShared,
      shared_with: els.journalSharedWith.value.trim(),
    };
  }

  function saveLocalUnsavedDraft() {
    if (state.editingEntryId || !state.user) return;
    const payload = getComposerPayload("draft");
    const isEmpty =
      !payload.title &&
      !payload.body &&
      !payload.gratitude &&
      !payload.weather &&
      !payload.location &&
      !payload.tags &&
      payload.mood === "Calm" &&
      payload.energy === 3;

    const key = `${LOCAL_DRAFT_KEY}_${state.user.id}`;
    if (isEmpty) {
      localStorage.removeItem(key);
      els.draftAutosaveHint.textContent = "Ctrl + Enter to log";
      return;
    }
    localStorage.setItem(key, JSON.stringify(payload));
    els.draftAutosaveHint.textContent = "Unsaved changes kept locally";
  }

  function restoreLocalUnsavedDraft() {
    if (!state.user) return false;
    const key = `${LOCAL_DRAFT_KEY}_${state.user.id}`;
    try {
      const raw = localStorage.getItem(key);
      if (!raw) return false;
      const saved = JSON.parse(raw);
      els.journalTitle.value = saved.title || "";
      els.journalBody.value = saved.body || "";
      els.journalDate.value = saved.entry_date || todayIso();
      els.journalGratitude.value = saved.gratitude || "";
      els.journalWeather.value = saved.weather || "";
      els.journalLocation.value = saved.location || "";
      els.journalTags.value = saved.tags || "";
      els.journalSharedWith.value = saved.shared_with || "";
      setSelectedMood(saved.mood || "Calm");
      setSelectedEnergy(saved.energy || 3);
      setComposerPinned(Boolean(saved.pinned));
      setComposerShared(Boolean(saved.is_shared));
      autoResizeBody();
      updateComposerMetrics();
      els.draftAutosaveHint.textContent = "Restored unsaved draft";
      return true;
    } catch {
      localStorage.removeItem(key);
      return false;
    }
  }

  function startNewNote(clearStorage = true, focusTitle = false) {
    state.editingEntryId = null;
    state.editingWasDraft = false;
    els.journalTitle.value = "";
    els.journalBody.value = "";
    els.journalDate.value = todayIso();
    els.journalGratitude.value = "";
    els.journalWeather.value = "";
    els.journalLocation.value = "";
    els.journalTags.value = "";
    els.journalSharedWith.value = "";
    setSelectedMood("Calm");
    setSelectedEnergy(3);
    setComposerPinned(false);
    setComposerShared(false);
    setContextOpen(false);
    els.composerStateBadge.textContent = "New Note";
    els.composerStateBadge.className = "editor-status-pill";
    els.journalSubmit.textContent = "Log Entry";
    els.journalSaveDraft.textContent = "Save Draft";
    els.editorDeleteBtn.classList.add("is-hidden");
    els.promptBanner.classList.add("is-hidden");
    if (clearStorage && state.user) {
      localStorage.removeItem(`${LOCAL_DRAFT_KEY}_${state.user.id}`);
    }
    els.draftAutosaveHint.textContent = "Ctrl + Enter to log";
    autoResizeBody();
    updateComposerMetrics();
    renderJournal();
    if (focusTitle) {
      setMobileEditorOpen(true);
      els.journalTitle.focus();
    }
  }

  function openNoteInEditor(entry, openMobile = true) {
    if (!entry) return;
    state.editingEntryId = entry.id;
    state.editingWasDraft = entry.status === "draft";

    els.journalTitle.value = entry.title || "";
    els.journalBody.value = entry.body || "";
    els.journalDate.value = entry.entry_date || todayIso();
    els.journalGratitude.value = entry.gratitude || "";
    els.journalWeather.value = entry.weather || "";
    els.journalLocation.value = entry.location || "";
    els.journalTags.value = entry.tags || "";
    els.journalSharedWith.value = entry.shared_with || "";
    setSelectedMood(entry.mood || "Calm");
    setSelectedEnergy(entry.energy || 3);
    setComposerPinned(Boolean(entry.pinned));
    setComposerShared(Boolean(entry.is_shared));

    const hasDetails = Boolean(entry.gratitude || entry.weather || entry.location || entry.tags);
    setContextOpen(hasDetails);

    els.composerStateBadge.textContent = state.editingWasDraft ? "Draft" : "Logged";
    els.composerStateBadge.className = `editor-status-pill ${state.editingWasDraft ? "is-draft" : "is-logged"}`;
    els.journalSubmit.textContent = state.editingWasDraft ? "Publish" : "Update";
    els.journalSaveDraft.textContent = state.editingWasDraft ? "Save Draft" : "Move to Drafts";
    els.editorDeleteBtn.classList.remove("is-hidden");
    els.draftAutosaveHint.textContent = "Editing saved note · Ctrl + Enter to update";
    els.promptBanner.classList.add("is-hidden");

    autoResizeBody();
    updateComposerMetrics();
    renderJournal();

    if (openMobile) {
      setMobileEditorOpen(true);
    }
  }

  function computeStreak(entries) {
    const dates = new Set(
      entries
        .filter((e) => e.status !== "draft" && e.entry_date)
        .map((e) => e.entry_date)
    );
    if (dates.size === 0) return 0;

    const cursor = new Date();
    const fmt = (d) =>
      `${d.getFullYear()}-${String(d.getMonth() + 1).padStart(2, "0")}-${String(d.getDate()).padStart(2, "0")}`;

    if (!dates.has(fmt(cursor))) {
      cursor.setDate(cursor.getDate() - 1);
      if (!dates.has(fmt(cursor))) return 0;
    }

    let streak = 0;
    while (dates.has(fmt(cursor))) {
      streak++;
      cursor.setDate(cursor.getDate() - 1);
    }
    return streak;
  }

  function sortEntries(entries) {
    return [...entries].sort((a, b) => {
      const pinDiff = Number(Boolean(b.pinned)) - Number(Boolean(a.pinned));
      if (pinDiff !== 0) return pinDiff;
      const dateDiff = String(b.entry_date || "").localeCompare(String(a.entry_date || ""));
      if (dateDiff !== 0) return dateDiff;
      return b.id - a.id;
    });
  }

  function renderSidebarMeta() {
    const logged = state.entries.filter((e) => e.status !== "draft").length;
    const drafts = state.entries.length - logged;
    const pinned = state.entries.filter((e) => e.pinned).length;
    const streak = computeStreak(state.entries);

    els.journalCount.textContent = String(state.entries.length);
    els.sharedCount.textContent = String(state.sharedEntries.length);
    els.statLogged.textContent = String(logged);
    els.statDrafts.textContent = String(drafts);
    els.statStreak.textContent = `${streak}d`;
    els.shortcutPinnedCount.textContent = String(pinned);
    els.shortcutDraftsCount.textContent = String(drafts);

    const today = todayIso();
    const dueToday = state.todos.filter((t) => !t.completed && t.due_date && t.due_date <= today).length;
    els.shortcutTodayCount.textContent = String(dueToday);

    const tagCounts = new Map();
    state.entries.forEach((entry) => {
      parseTags(entry.tags).forEach((tag) => {
        const key = tag.toLowerCase();
        const existing = tagCounts.get(key) || { label: tag, count: 0 };
        existing.count++;
        tagCounts.set(key, existing);
      });
    });

    const sortedTags = Array.from(tagCounts.values())
      .sort((a, b) => b.count - a.count || a.label.localeCompare(b.label))
      .slice(0, 12);

    if (sortedTags.length === 0) {
      els.sidebarTagsBlock.classList.add("is-hidden");
    } else {
      els.sidebarTagsBlock.classList.remove("is-hidden");
      els.sidebarTagsList.innerHTML = sortedTags
        .map((t) => {
          const isActive = state.journalTagFilter.toLowerCase() === t.label.toLowerCase();
          return `<button type="button" class="sidebar-tag-chip ${isActive ? "is-active" : ""}" data-sidebar-tag="${escapeHtml(t.label)}">#${escapeHtml(t.label)}</button>`;
        })
        .join("");
    }
  }

  function renderJournal() {
    renderSidebarMeta();

    if (state.journalTagFilter) {
      els.activeTagBar.classList.remove("is-hidden");
      els.activeTagClear.textContent = `#${state.journalTagFilter} ×`;
    } else {
      els.activeTagBar.classList.add("is-hidden");
    }

    const q = state.searchQuery.trim().toLowerCase();
    const filtered = sortEntries(state.entries).filter((entry) => {
      if (state.journalFilter === "published" && entry.status === "draft") return false;
      if (state.journalFilter === "draft" && entry.status !== "draft") return false;
      if (state.journalFilter === "pinned" && !entry.pinned) return false;
      if (state.journalMoodFilter && entry.mood !== state.journalMoodFilter) return false;
      if (state.journalTagFilter) {
        const entryTags = parseTags(entry.tags).map((t) => t.toLowerCase());
        if (!entryTags.includes(state.journalTagFilter.toLowerCase())) return false;
      }
      if (q) {
        const haystack = [
          entry.title,
          entry.body,
          entry.mood,
          entry.weather,
          entry.location,
          entry.tags,
          entry.gratitude,
          entry.entry_date,
        ]
          .join(" ")
          .toLowerCase();
        if (!haystack.includes(q)) return false;
      }
      return true;
    });

    if (filtered.length === 0) {
      const hasFilters =
        state.journalFilter !== "all" ||
        state.journalMoodFilter ||
        state.searchQuery.trim() ||
        state.journalTagFilter;

      els.journalList.innerHTML = `
        <div class="empty-state">
          <p class="empty-state-title">${hasFilters ? "No matching notes" : "Your private journal is ready"}</p>
          <p class="empty-state-text">${
            hasFilters
              ? "Clear a filter or try another search term."
              : "Click New Note to start writing or save a mood draft."
          }</p>
        </div>
      `;
      return;
    }

    els.journalList.innerHTML = filtered
      .map((entry) => {
        const isDraft = entry.status === "draft";
        const isSelected = state.editingEntryId === entry.id;
        const tags = parseTags(entry.tags).slice(0, 2);
        const excerpt =
          entry.body ||
          (entry.gratitude ? `Highlight: ${entry.gratitude}` : "") ||
          [entry.weather, entry.location].filter(Boolean).join(" · ") ||
          `Energy ${entry.energy || 3}/5`;

        return `
          <button type="button" class="note-snippet ${isSelected ? "is-selected" : ""} ${isDraft ? "is-draft" : ""}" data-open-note="${entry.id}">
            <div class="snippet-top">
              <h3 class="snippet-title">${escapeHtml(entry.title || "Untitled")}</h3>
              <div class="snippet-badges">
                ${isDraft ? `<span class="mini-badge mini-badge-draft">Draft</span>` : ""}
                ${entry.is_shared && !isDraft ? `<span class="mini-badge mini-badge-shared">Shared</span>` : ""}
                ${entry.pinned ? `<span class="mini-badge mini-badge-pin">Pinned</span>` : ""}
              </div>
            </div>
            <p class="snippet-excerpt">${escapeHtml(excerpt)}</p>
            <div class="snippet-footer">
              <span class="snippet-meta-left">
                <span>${escapeHtml(formatEntryDate(entry.entry_date, entry.created_at))}</span>
                <span class="snippet-mood">
                  <span class="mood-dot ${moodClass(entry.mood)}"></span>
                  ${escapeHtml(entry.mood || "Calm")}
                </span>
              </span>
              ${
                tags.length
                  ? `<span class="snippet-tags">${tags.map((t) => `<span class="snippet-tag">#${escapeHtml(t)}</span>`).join("")}</span>`
                  : ""
              }
            </div>
          </button>
        `;
      })
      .join("");
  }

  /* ========================================================================
     Shared With Me (Read-Only Opt-In Feed)
     ======================================================================== */

  function renderSharedAuthorFilter() {
    const authors = new Map();
    state.sharedEntries.forEach((e) => {
      if (e.author_username) {
        authors.set(e.author_username, e.author_name || e.author_username);
      }
    });
    const current = state.sharedAuthorFilter;
    const opts = [`<option value="">All authors</option>`];
    authors.forEach((name, uname) => {
      opts.push(
        `<option value="${escapeHtml(uname)}" ${current === uname ? "selected" : ""}>${escapeHtml(name)} (@${escapeHtml(uname)})</option>`
      );
    });
    els.sharedAuthorFilter.innerHTML = opts.join("");
  }

  function renderSharedReader(entry) {
    if (!entry) {
      els.sharedReader.innerHTML = `
        <div class="empty-state">
          <p class="empty-state-title">Select a shared note</p>
          <p class="empty-state-text">Entries that other users explicitly share with you will appear here.</p>
        </div>
      `;
      return;
    }

    const authorName = entry.author_name || entry.author_username || "Member";
    const authorHandle = entry.author_username ? `@${entry.author_username}` : "";
    const tags = parseTags(entry.tags);
    const details = [entry.weather, entry.location].filter(Boolean).join(" · ");

    els.sharedReader.innerHTML = `
      <div class="shared-author-banner">
        <span class="account-avatar">${escapeHtml(initials(authorName))}</span>
        <div class="shared-author-meta">
          <span class="shared-author-name">${escapeHtml(authorName)}</span>
          <span class="shared-author-sub">${escapeHtml(authorHandle)} &middot; Shared on ${escapeHtml(formatEntryDate(entry.entry_date, entry.created_at))}</span>
        </div>
      </div>

      <h2 class="shared-doc-title">${escapeHtml(entry.title || "Untitled")}</h2>

      <div class="shared-doc-meta">
        <span class="snippet-mood">
          <span class="mood-dot ${moodClass(entry.mood)}"></span>
          ${escapeHtml(entry.mood || "Calm")}
        </span>
        <span>&middot; Energy ${entry.energy || 3}/5</span>
        ${details ? `<span>&middot; ${escapeHtml(details)}</span>` : ""}
      </div>

      ${entry.body ? `<p class="shared-doc-body">${escapeHtml(entry.body)}</p>` : ""}

      ${
        entry.gratitude
          ? `<div class="shared-doc-gratitude"><strong>Highlight:</strong> ${escapeHtml(entry.gratitude)}</div>`
          : ""
      }

      ${
        tags.length
          ? `<div class="shared-doc-tags">${tags.map((t) => `<span class="snippet-tag">#${escapeHtml(t)}</span>`).join("")}</div>`
          : ""
      }
    `;
  }

  function renderShared() {
    renderSidebarMeta();
    renderSharedAuthorFilter();

    const q = state.searchQuery.trim().toLowerCase();
    const filtered = state.sharedEntries.filter((entry) => {
      if (state.sharedAuthorFilter && entry.author_username !== state.sharedAuthorFilter) return false;
      if (q) {
        const hay = [
          entry.title,
          entry.body,
          entry.mood,
          entry.tags,
          entry.gratitude,
          entry.author_name,
          entry.author_username,
        ]
          .join(" ")
          .toLowerCase();
        if (!hay.includes(q)) return false;
      }
      return true;
    });

    if (filtered.length === 0) {
      els.sharedList.innerHTML = `
        <div class="empty-state">
          <p class="empty-state-title">Nothing shared yet</p>
          <p class="empty-state-text">When a friend marks a logged entry as Shared, it shows up here.</p>
        </div>
      `;
      renderSharedReader(null);
      return;
    }

    const active = filtered.find((e) => e.id === state.selectedSharedId) || filtered[0];
    state.selectedSharedId = active ? active.id : null;

    els.sharedList.innerHTML = filtered
      .map((entry) => {
        const isSelected = entry.id === state.selectedSharedId;
        const author = entry.author_name || entry.author_username || "Member";
        const excerpt = entry.body || entry.gratitude || `Mood: ${entry.mood || "Calm"}`;
        return `
          <button type="button" class="note-snippet ${isSelected ? "is-selected" : ""}" data-open-shared="${entry.id}">
            <div class="snippet-top">
              <h3 class="snippet-title">${escapeHtml(entry.title || "Untitled")}</h3>
              <span class="mini-badge mini-badge-shared">${escapeHtml(author)}</span>
            </div>
            <p class="snippet-excerpt">${escapeHtml(excerpt)}</p>
            <div class="snippet-footer">
              <span class="snippet-meta-left">
                <span>${escapeHtml(formatEntryDate(entry.entry_date, entry.created_at))}</span>
                <span class="snippet-mood">
                  <span class="mood-dot ${moodClass(entry.mood)}"></span>
                  ${escapeHtml(entry.mood || "Calm")}
                </span>
              </span>
              <span>@${escapeHtml(entry.author_username || "")}</span>
            </div>
          </button>
        `;
      })
      .join("");

    renderSharedReader(active);
  }

  async function saveJournalEntry(status) {
    const payload = getComposerPayload(status);

    if (
      status !== "draft" &&
      !payload.title &&
      !payload.body &&
      !payload.gratitude &&
      !payload.tags
    ) {
      showToast("Write a note, add a highlight, or click Save Draft for a mood check-in");
      return;
    }

    try {
      if (state.editingEntryId) {
        const updated = await api(`/api/journal/${state.editingEntryId}`, {
          method: "PUT",
          body: JSON.stringify(payload),
        });
        state.entries = state.entries.map((item) =>
          item.id === updated.id ? updated : item
        );
        const wasDraft = state.editingWasDraft;
        openNoteInEditor(updated, false);
        if (wasDraft && status === "published") {
          showToast(updated.is_shared ? "Published & shared" : "Draft published");
        } else if (status === "draft") {
          showToast("Draft saved");
        } else {
          showToast(updated.is_shared ? "Note updated (Shared)" : "Note updated (Private)");
        }
      } else {
        const created = await api("/api/journal", {
          method: "POST",
          body: JSON.stringify(payload),
        });
        state.entries.unshift(created);
        if (state.user) localStorage.removeItem(`${LOCAL_DRAFT_KEY}_${state.user.id}`);
        openNoteInEditor(created, false);
        showToast(
          status === "draft"
            ? "Saved to drafts"
            : created.is_shared
            ? "Entry logged & shared"
            : "Entry logged (Private)"
        );
      }
    } catch (err) {
      showToast(err.message);
    }
  }

  /* ========================================================================
     Tasks (Private Per User)
     ======================================================================== */

  function setTodoPriority(prio) {
    state.todoPriority = prio || "normal";
    els.todoPrioPills.forEach((pill) => {
      pill.classList.toggle("is-selected", pill.dataset.todoPrio === state.todoPriority);
    });
  }

  function setTodoNoteOpen(open) {
    state.todoNoteOpen = Boolean(open);
    els.todoNoteDrawer.classList.toggle("is-hidden", !state.todoNoteOpen);
    els.todoNoteToggle.setAttribute("aria-expanded", state.todoNoteOpen ? "true" : "false");
    els.todoNoteToggle.textContent = state.todoNoteOpen ? "− Note" : "+ Note";
  }

  function resetTodoComposer() {
    state.editingTodoId = null;
    els.todoInput.value = "";
    els.todoNotes.value = "";
    els.todoCategory.value = "General";
    els.todoDueDate.value = "";
    setTodoPriority("normal");
    setTodoNoteOpen(false);
    els.todoSubmit.textContent = "Add Task";
    els.todoCancelEdit.classList.add("is-hidden");
  }

  function formatDueBadge(dueDate, isCompleted) {
    if (!dueDate || !/^\d{4}-\d{2}-\d{2}$/.test(dueDate)) return "";
    const today = todayIso();
    const [y, m, d] = dueDate.split("-").map(Number);
    const dt = new Date(y, m - 1, d);
    const shortLabel = dt.toLocaleDateString(undefined, { month: "short", day: "numeric" });

    if (isCompleted) return `<span class="todo-chip">Due ${escapeHtml(shortLabel)}</span>`;
    if (dueDate < today) return `<span class="todo-chip todo-chip-overdue">Overdue · ${escapeHtml(shortLabel)}</span>`;
    if (dueDate === today) return `<span class="todo-chip todo-chip-today">Due Today</span>`;
    return `<span class="todo-chip">Due ${escapeHtml(shortLabel)}</span>`;
  }

  function formatCompletedStamp(iso) {
    if (!iso) return "Done";
    const dt = new Date(iso);
    if (Number.isNaN(dt.getTime())) return "Done";
    return `Done · ${dt.toLocaleDateString(undefined, { month: "short", day: "numeric" })}`;
  }

  function prioRank(p) {
    if (p === "high") return 0;
    if (p === "normal") return 1;
    return 2;
  }

  function sortTodoItems(list) {
    const mode = state.todoSort;
    return [...list].sort((a, b) => {
      if (mode === "newest") return b.id - a.id;
      if (mode === "priority") {
        const pd = prioRank(a.priority) - prioRank(b.priority);
        if (pd !== 0) return pd;
        return b.id - a.id;
      }
      if (mode === "due") {
        const ad = a.due_date || "9999-12-31";
        const bd = b.due_date || "9999-12-31";
        if (ad !== bd) return ad.localeCompare(bd);
        return prioRank(a.priority) - prioRank(b.priority);
      }
      const pd = prioRank(a.priority) - prioRank(b.priority);
      if (pd !== 0) return pd;
      const ad = a.due_date || "9999-12-31";
      const bd = b.due_date || "9999-12-31";
      if (ad !== bd) return ad.localeCompare(bd);
      return b.id - a.id;
    });
  }

  function renderTodoCard(todo) {
    const prioClass =
      todo.priority === "high" ? "prio-high" : todo.priority === "low" ? "prio-low" : "prio-normal";
    const prioBadge =
      todo.priority === "high"
        ? `<span class="priority-tag is-high">High</span>`
        : todo.priority === "low"
        ? `<span class="priority-tag is-low">Low</span>`
        : "";
    const categoryBadge =
      todo.category && todo.category !== "General"
        ? `<span class="todo-chip">${escapeHtml(todo.category)}</span>`
        : "";
    const dueBadge = formatDueBadge(todo.due_date, todo.completed);
    const doneBadge = todo.completed
      ? `<span class="todo-chip-done">&#10003; ${escapeHtml(formatCompletedStamp(todo.completed_at))}</span>`
      : "";

    return `
      <li class="todo-item ${prioClass} ${todo.completed ? "is-completed" : ""}" data-id="${todo.id}">
        <input
          type="checkbox"
          class="todo-check"
          data-action="toggle-todo"
          data-id="${todo.id}"
          ${todo.completed ? "checked" : ""}
          aria-label="Mark ${escapeHtml(todo.title)} as ${todo.completed ? "incomplete" : "complete"}"
        />
        <div class="todo-body">
          <div class="todo-text">${escapeHtml(todo.title)}</div>
          ${todo.notes ? `<p class="todo-note">${escapeHtml(todo.notes)}</p>` : ""}
          ${
            doneBadge || prioBadge || categoryBadge || dueBadge
              ? `<div class="todo-meta-row">${doneBadge}${prioBadge}${categoryBadge}${dueBadge}</div>`
              : ""
          }
        </div>
        <div class="todo-item-actions">
          ${
            todo.completed
              ? `<button type="button" class="icon-btn" data-action="restore-todo" data-id="${todo.id}">Restore</button>`
              : `<button type="button" class="icon-btn" data-action="edit-todo" data-id="${todo.id}">Edit</button>`
          }
          <button type="button" class="icon-btn is-danger" data-action="delete-todo" data-id="${todo.id}">Delete</button>
        </div>
      </li>
    `;
  }

  function renderTodos() {
    const today = todayIso();
    const total = state.todos.length;
    const activeAll = state.todos.filter((t) => !t.completed);
    const completedAll = state.todos.filter((t) => t.completed);
    const dueTodayCount = activeAll.filter((t) => t.due_date && t.due_date <= today).length;

    els.todoCount.textContent = String(activeAll.length);
    els.todoStatActive.textContent = String(activeAll.length);
    els.todoStatToday.textContent = String(dueTodayCount);
    els.todoStatDone.textContent = String(completedAll.length);
    els.shortcutTodayCount.textContent = String(dueTodayCount);

    const pct = total === 0 ? 0 : Math.round((completedAll.length / total) * 100);
    els.todoSummary.textContent =
      total === 0
        ? "No tasks yet"
        : activeAll.length === 0
        ? `100% completed (${total}/${total})`
        : `${pct}% done · ${completedAll.length} of ${total} tasks`;

    els.todoProgressFill.style.width = `${pct}%`;
    els.clearCompleted.classList.toggle("is-hidden", completedAll.length === 0);

    const q = state.searchQuery.trim().toLowerCase();
    const filtered = state.todos.filter((todo) => {
      if (state.todoFilter === "active" && todo.completed) return false;
      if (state.todoFilter === "completed" && !todo.completed) return false;
      if (state.todoFilter === "today" && (todo.completed || !todo.due_date || todo.due_date > today)) return false;
      if (state.todoFilter === "upcoming" && (todo.completed || !todo.due_date || todo.due_date <= today)) return false;
      if (state.todoFilter === "high" && (todo.completed || todo.priority !== "high")) return false;
      if (state.todoCategoryFilter && (todo.category || "General") !== state.todoCategoryFilter) return false;
      if (q) {
        const hay = `${todo.title} ${todo.notes || ""} ${todo.category || ""} ${todo.priority || ""}`.toLowerCase();
        if (!hay.includes(q)) return false;
      }
      return true;
    });

    if (filtered.length === 0) {
      const hasFilters = state.todoFilter !== "all" || state.todoCategoryFilter || state.searchQuery.trim();
      els.todoList.innerHTML = `
        <div class="empty-state">
          <p class="empty-state-title">${hasFilters ? "No matching tasks" : "No tasks yet"}</p>
          <p class="empty-state-text">${hasFilters ? "Try another filter or clear your search." : "Add a task above with priority, category, or due date."}</p>
        </div>
      `;
      return;
    }

    const activeItems = sortTodoItems(filtered.filter((t) => !t.completed));
    const doneItems = [...filtered.filter((t) => t.completed)].sort(
      (a, b) => String(b.completed_at || "").localeCompare(String(a.completed_at || "")) || b.id - a.id
    );

    const blocks = [];
    if (activeItems.length > 0) {
      const heading =
        state.todoFilter === "all" && doneItems.length > 0
          ? `<div class="todo-group-header">Active &middot; ${activeItems.length}</div>`
          : "";
      blocks.push(`<div>${heading}<ul class="todo-list">${activeItems.map(renderTodoCard).join("")}</ul></div>`);
    }
    if (doneItems.length > 0) {
      const heading =
        state.todoFilter === "all" || state.todoFilter === "completed"
          ? `<div class="todo-group-header is-completed-header">Completed &middot; ${doneItems.length}</div>`
          : "";
      blocks.push(`<div>${heading}<ul class="todo-list">${doneItems.map(renderTodoCard).join("")}</ul></div>`);
    }

    els.todoList.innerHTML = blocks.join("");
  }

  function renderTrash() {
    const total = state.trashEntries.length + state.trashTodos.length;
    els.trashCount.textContent = String(total);
    els.emptyTrashBtn.classList.toggle("is-hidden", total === 0);

    if (total === 0) {
      els.trashContent.innerHTML = `
        <div class="empty-state">
          <p class="empty-state-title">Trash is empty</p>
          <p class="empty-state-text">Accidentally deleted journal notes and tasks appear here so you can restore them anytime.</p>
        </div>
      `;
      return;
    }

    const blocks = [];
    if (state.trashEntries.length > 0) {
      blocks.push(`
        <div>
          <div class="todo-group-header">Deleted Journal Notes &middot; ${state.trashEntries.length}</div>
          <div class="todo-list">
            ${state.trashEntries
              .map(
                (entry) => `
                  <div class="trash-item">
                    <div class="trash-item-info">
                      <div class="trash-item-title">${escapeHtml(entry.title || "Untitled")}</div>
                      <div class="trash-item-meta">${escapeHtml(entry.mood || "Calm")} &middot; ${escapeHtml(formatEntryDate(entry.entry_date, entry.created_at))}</div>
                    </div>
                    <div class="trash-item-actions">
                      <button type="button" class="btn btn-green btn-sm" data-trash-action="restore-journal" data-id="${entry.id}">Restore</button>
                      <button type="button" class="icon-btn is-danger" data-trash-action="purge-journal" data-id="${entry.id}">Delete forever</button>
                    </div>
                  </div>
                `
              )
              .join("")}
          </div>
        </div>
      `);
    }

    if (state.trashTodos.length > 0) {
      blocks.push(`
        <div>
          <div class="todo-group-header">Deleted Tasks &middot; ${state.trashTodos.length}</div>
          <div class="todo-list">
            ${state.trashTodos
              .map(
                (todo) => `
                  <div class="trash-item">
                    <div class="trash-item-info">
                      <div class="trash-item-title">${escapeHtml(todo.title)}</div>
                      <div class="trash-item-meta">${escapeHtml(todo.category || "General")} &middot; ${escapeHtml(todo.priority || "normal")} priority</div>
                    </div>
                    <div class="trash-item-actions">
                      <button type="button" class="btn btn-green btn-sm" data-trash-action="restore-todo" data-id="${todo.id}">Restore</button>
                      <button type="button" class="icon-btn is-danger" data-trash-action="purge-todo" data-id="${todo.id}">Delete forever</button>
                    </div>
                  </div>
                `
              )
              .join("")}
          </div>
        </div>
      `);
    }

    els.trashContent.innerHTML = blocks.join("");
  }

  async function refreshTrash() {
    const data = await api("/api/trash");
    state.trashEntries = data.entries || [];
    state.trashTodos = data.todos || [];
    renderTrash();
  }

  function downloadTextFile(filename, content, mime = "text/plain;charset=utf-8") {
    const blob = new Blob([content], { type: mime });
    const url = URL.createObjectURL(blob);
    const a = document.createElement("a");
    a.href = url;
    a.download = filename;
    document.body.appendChild(a);
    a.click();
    a.remove();
    setTimeout(() => URL.revokeObjectURL(url), 1000);
  }

  function entriesToMarkdown(ownerLabel, entries) {
    const lines = [
      `# Paddinnggton Notes Journal Export — ${ownerLabel}`,
      `Exported on ${new Date().toISOString().slice(0, 10)}`,
      "",
    ];
    entries.forEach((e) => {
      lines.push(`## ${e.title || "Untitled"}`);
      const meta = [
        e.entry_date || "",
        e.mood ? `Mood: ${e.mood}` : "",
        e.energy ? `Energy: ${e.energy}/5` : "",
        e.weather || "",
        e.location || "",
        e.status === "draft" ? "(Draft)" : "",
      ].filter(Boolean);
      if (meta.length) lines.push(`*${meta.join(" · ")}*`, "");
      if (e.body) lines.push(e.body, "");
      if (e.gratitude) lines.push(`> **Highlight:** ${e.gratitude}`, "");
      if (e.tags) lines.push(`Tags: ${e.tags}`, "");
      lines.push("---", "");
    });
    return lines.join("\n");
  }

  function renderLegacySettings() {
    const ls = state.legacySettings || {};
    const enabled = Boolean(ls.legacy_enabled);
    const contact = ls.legacy_contact_username || "";
    const note = ls.legacy_note || "";
    const grants = ls.granted_to_me || [];

    els.legacyGrantsCount.textContent = String(grants.length);
    els.legacyEnabledCheck.checked = enabled;
    els.legacyContactInput.value = contact;
    els.legacyNoteInput.value = note;
    els.legacyRevokeBtn.classList.toggle("is-hidden", !enabled);

    els.legacyStatusPill.textContent = enabled ? `Active: @${contact}` : "Off (Private)";
    els.legacyStatusPill.className = `editor-status-pill ${enabled ? "is-logged" : ""}`;

    els.legacyUsersDatalist.innerHTML = state.otherUsers
      .map((u) => `<option value="${escapeHtml(u.username)}">${escapeHtml(u.display_name || u.username)}</option>`)
      .join("");

    if (grants.length === 0) {
      els.legacyGrantsList.innerHTML = `
        <div class="empty-state">
          <p class="empty-state-title">No legacy access granted yet</p>
          <p class="empty-state-text">If another user names you as their trusted Legacy Contact in their settings, their read-only archive will appear here.</p>
        </div>
      `;
    } else {
      els.legacyGrantsList.innerHTML = grants
        .map(
          (g) => `
            <div class="trash-item">
              <div class="trash-item-info">
                <div class="trash-item-title">${escapeHtml(g.display_name || g.username)} (@${escapeHtml(g.username)})</div>
                <div class="trash-item-meta">${
                  g.legacy_note
                    ? escapeHtml(g.legacy_note)
                    : "Designated you as their trusted Legacy Contact"
                }</div>
              </div>
              <div class="trash-item-actions">
                <button type="button" class="btn btn-green btn-sm" data-legacy-open="${escapeHtml(g.username)}">View Archive</button>
                <button type="button" class="btn btn-secondary btn-sm" data-legacy-export="${escapeHtml(g.username)}">Export .md</button>
              </div>
            </div>
          `
        )
        .join("");
    }
  }

  function renderLegacyArchiveViewer() {
    const archive = state.activeLegacyArchive;
    if (!archive) {
      els.legacyArchiveViewer.classList.add("is-hidden");
      els.legacyArchiveViewer.innerHTML = "";
      return;
    }

    const owner = archive.owner || {};
    const entries = archive.entries || [];
    const ownerName = owner.display_name || owner.username || "User";

    els.legacyArchiveViewer.classList.remove("is-hidden");
    els.legacyArchiveViewer.innerHTML = `
      <div class="legacy-archive-header">
        <div>
          <strong>${escapeHtml(ownerName)}'s Legacy Journal Archive</strong>
          <div class="trash-item-meta">${entries.length} ${entries.length === 1 ? "entry" : "entries"}${
            owner.legacy_note ? ` · "${escapeHtml(owner.legacy_note)}"` : ""
          }</div>
        </div>
        <div class="settings-actions">
          <button type="button" class="btn btn-green btn-sm" id="legacy-viewer-export">Download .md</button>
          <button type="button" class="btn btn-secondary btn-sm" id="legacy-viewer-close">Close</button>
        </div>
      </div>
      ${
        entries.length === 0
          ? `<div class="empty-state"><p class="empty-state-title">No journal entries in this archive</p></div>`
          : entries
              .map((e) => {
                const details = [
                  formatEntryDate(e.entry_date, e.created_at),
                  e.mood || "Calm",
                  `Energy ${e.energy || 3}/5`,
                  e.weather,
                  e.location,
                ]
                  .filter(Boolean)
                  .join(" · ");
                return `
                  <article class="legacy-entry-card">
                    <h3>${escapeHtml(e.title || "Untitled")}</h3>
                    <div class="legacy-entry-meta">${escapeHtml(details)}</div>
                    ${e.body ? `<p class="legacy-entry-body">${escapeHtml(e.body)}</p>` : ""}
                    ${
                      e.gratitude
                        ? `<div class="shared-doc-gratitude"><strong>Highlight:</strong> ${escapeHtml(e.gratitude)}</div>`
                        : ""
                    }
                  </article>
                `;
              })
              .join("")
      }
    `;
  }

  async function loadUserWorkspace() {
    try {
      const [health, journalData, sharedData, todoData, usersData, trashData, legacyData] = await Promise.all([
        api("/api/health"),
        api("/api/journal"),
        api("/api/journal/shared"),
        api("/api/todos"),
        api("/api/users"),
        api("/api/trash"),
        api("/api/account/legacy"),
      ]);
      if (health && health.runtime) {
        els.serverStatus.textContent = health.runtime;
      }
      state.entries = journalData.entries || [];
      state.sharedEntries = sharedData.entries || [];
      state.todos = todoData.todos || [];
      state.otherUsers = usersData.users || [];
      state.trashEntries = trashData.entries || [];
      state.trashTodos = trashData.todos || [];
      state.legacySettings = legacyData || state.legacySettings;
      state.activeLegacyArchive = null;

      renderShareUserChips();

      const restoredLocal = restoreLocalUnsavedDraft();
      if (!restoredLocal && state.entries.length > 0 && window.innerWidth > 768) {
        openNoteInEditor(sortEntries(state.entries)[0], false);
      } else {
        startNewNote(false, false);
      }
      renderShared();
      renderTodos();
      renderTrash();
      renderLegacySettings();
      renderLegacyArchiveViewer();
    } catch (err) {
      showToast(err.message || "Failed to load workspace");
    }
  }

  async function checkSessionAndBoot() {
    try {
      const data = await api("/api/auth/me");
      if (data.authenticated && data.user) {
        showWorkspace(data.user);
        setSection(sectionFromLocation(), false);
        await loadUserWorkspace();
      } else {
        showAuthScreen();
      }
    } catch {
      showAuthScreen();
    }
  }

  /* ========================================================================
     Event Listeners
     ======================================================================== */

  function toggleTheme() {
    const current = document.documentElement.getAttribute("data-theme");
    applyTheme(current === "dark" ? "light" : "dark");
  }

  els.themeToggle.addEventListener("click", toggleTheme);
  els.mobileThemeToggle.addEventListener("click", toggleTheme);
  els.authThemeToggle.addEventListener("click", toggleTheme);

  els.authTabs.forEach((tab) => {
    tab.addEventListener("click", () => setAuthMode(tab.dataset.authMode));
  });

  els.authForm.addEventListener("submit", async (e) => {
    e.preventDefault();
    els.authError.classList.add("is-hidden");
    els.authSuccess.classList.add("is-hidden");

    const username = els.authUsername.value.trim();
    const display_name = els.authDisplayName.value.trim();
    const recovery_key = els.authRecoveryKey.value.trim();
    const password = els.authPassword.value;

    try {
      if (state.authMode === "reset") {
        const data = await api("/api/auth/reset-password", {
          method: "POST",
          body: JSON.stringify({ username, recovery_key, new_password: password }),
        });
        setAuthMode("login");
        els.authPassword.value = "";
        els.authSuccess.textContent = "Password reset! Sign in with your new password.";
        els.authSuccess.classList.remove("is-hidden");
        if (data.recovery_key) {
          showRecoveryModal(data.recovery_key);
        }
        return;
      }

      const endpoint = state.authMode === "register" ? "/api/auth/register" : "/api/auth/login";
      const body =
        state.authMode === "register"
          ? { username, display_name, password }
          : { username, password };

      const data = await api(endpoint, { method: "POST", body: JSON.stringify(body) });
      showWorkspace(data.user);
      setSection(sectionFromLocation(), false);
      await loadUserWorkspace();
      if (data.recovery_key) {
        showRecoveryModal(data.recovery_key);
      } else {
        showToast(`Welcome, ${data.user.display_name || data.user.username}`);
      }
    } catch (err) {
      els.authError.textContent = err.message || "Authentication failed";
      els.authError.classList.remove("is-hidden");
    }
  });

  els.recoveryCopyBtn.addEventListener("click", async () => {
    try {
      await navigator.clipboard.writeText(els.recoveryKeyDisplay.textContent);
      showToast("Recovery key copied");
    } catch {
      showToast("Select and copy the key manually");
    }
  });

  els.recoveryDoneBtn.addEventListener("click", () => {
    els.recoveryModal.classList.add("is-hidden");
  });

  els.logoutBtn.addEventListener("click", async () => {
    try {
      await api("/api/auth/logout", { method: "POST" });
    } catch {
      /* ignore */
    }
    state.entries = [];
    state.sharedEntries = [];
    state.todos = [];
    state.editingEntryId = null;
    showAuthScreen();
    showToast("Signed out");
  });

  els.mobileMenuBtn.addEventListener("click", () => setSidebarOpen(true));
  els.sidebarCloseBtn.addEventListener("click", () => setSidebarOpen(false));
  els.sidebarBackdrop.addEventListener("click", () => setSidebarOpen(false));

  els.navTabs.forEach((tab) => {
    tab.addEventListener("click", () => setSection(tab.dataset.section));
  });

  [els.brandLink, els.mobileBrandLink].forEach((link) => {
    link.addEventListener("click", (e) => {
      e.preventDefault();
      setSection("journal");
    });
  });

  window.addEventListener("popstate", () => {
    if (state.user) setSection(sectionFromLocation(), false);
  });

  els.globalSearch.addEventListener("input", () => {
    state.searchQuery = els.globalSearch.value;
    renderJournal();
    renderShared();
    renderTodos();
  });

  function triggerNewNote() {
    setSection("journal");
    startNewNote(true, true);
  }

  els.newNoteCta.addEventListener("click", triggerNewNote);
  els.paneNewNoteBtn.addEventListener("click", triggerNewNote);

  els.newTaskCta.addEventListener("click", () => {
    setSection("todo");
    resetTodoComposer();
    els.todoInput.focus();
  });

  els.mobileNewBtn.addEventListener("click", () => {
    if (state.section === "todo") {
      resetTodoComposer();
      els.todoInput.focus();
    } else {
      triggerNewNote();
    }
  });

  els.mobileBackToNotes.addEventListener("click", () => setMobileEditorOpen(false));
  els.mobileBackToShared.addEventListener("click", () => setMobileSharedReaderOpen(false));

  els.shortcutBtns.forEach((btn) => {
    btn.addEventListener("click", () => {
      const target = btn.dataset.shortcut;
      if (target === "pinned" || target === "drafts") {
        setSection("journal");
        setMobileEditorOpen(false);
        state.journalFilter = target === "pinned" ? "pinned" : "draft";
        els.journalFilterPills.forEach((p) =>
          p.classList.toggle("is-active", p.dataset.jfilter === state.journalFilter)
        );
        renderJournal();
      } else if (target === "today-tasks") {
        setSection("todo");
        state.todoFilter = "today";
        els.filterPills.forEach((p) => p.classList.toggle("is-active", p.dataset.filter === "today"));
        renderTodos();
      }
    });
  });

  els.sidebarTagsList.addEventListener("click", (e) => {
    const chip = e.target.closest("[data-sidebar-tag]");
    if (!chip) return;
    const tag = chip.dataset.sidebarTag;
    setSection("journal");
    setMobileEditorOpen(false);
    state.journalTagFilter =
      state.journalTagFilter.toLowerCase() === tag.toLowerCase() ? "" : tag;
    renderJournal();
  });

  els.journalFilterPills.forEach((pill) => {
    pill.addEventListener("click", () => {
      state.journalFilter = pill.dataset.jfilter;
      els.journalFilterPills.forEach((p) => p.classList.toggle("is-active", p === pill));
      renderJournal();
    });
  });

  els.journalMoodFilter.addEventListener("change", () => {
    state.journalMoodFilter = els.journalMoodFilter.value;
    renderJournal();
  });

  els.activeTagClear.addEventListener("click", () => {
    state.journalTagFilter = "";
    renderJournal();
  });

  els.journalList.addEventListener("click", (e) => {
    const card = e.target.closest("[data-open-note]");
    if (!card) return;
    const id = Number(card.dataset.openNote);
    const entry = state.entries.find((item) => item.id === id);
    if (entry) openNoteInEditor(entry, true);
  });

  /* Shared View Events */
  els.sharedRefreshBtn.addEventListener("click", async () => {
    try {
      const data = await api("/api/journal/shared");
      state.sharedEntries = data.entries || [];
      renderShared();
      showToast("Shared feed refreshed");
    } catch (err) {
      showToast(err.message);
    }
  });

  els.sharedAuthorFilter.addEventListener("change", () => {
    state.sharedAuthorFilter = els.sharedAuthorFilter.value;
    renderShared();
  });

  els.sharedList.addEventListener("click", (e) => {
    const card = e.target.closest("[data-open-shared]");
    if (!card) return;
    state.selectedSharedId = Number(card.dataset.openShared);
    renderShared();
    setMobileSharedReaderOpen(true);
  });

  /* Editor Input & Toolbar */
  [
    els.journalTitle,
    els.journalBody,
    els.journalDate,
    els.journalGratitude,
    els.journalWeather,
    els.journalLocation,
    els.journalTags,
    els.journalSharedWith,
  ].forEach((el) => {
    el.addEventListener("input", () => {
      if (el === els.journalBody) autoResizeBody();
      updateComposerMetrics();
      saveLocalUnsavedDraft();
    });
  });

  els.journalBody.addEventListener("keydown", (e) => {
    if ((e.ctrlKey || e.metaKey) && e.key === "Enter") {
      e.preventDefault();
      saveJournalEntry("published");
    }
  });

  els.moodPills.forEach((pill) => {
    pill.addEventListener("click", () => {
      setSelectedMood(pill.dataset.mood);
      saveLocalUnsavedDraft();
    });
  });

  els.energyDots.forEach((dot) => {
    dot.addEventListener("click", () => {
      setSelectedEnergy(dot.dataset.energy);
      saveLocalUnsavedDraft();
    });
  });

  els.composerPinBtn.addEventListener("click", async () => {
    const nextPinned = !state.composerPinned;
    setComposerPinned(nextPinned);
    if (state.editingEntryId) {
      try {
        const updated = await api(`/api/journal/${state.editingEntryId}`, {
          method: "PATCH",
          body: JSON.stringify({ pinned: nextPinned }),
        });
        state.entries = state.entries.map((item) => (item.id === updated.id ? updated : item));
        renderJournal();
        showToast(nextPinned ? "Note pinned" : "Note unpinned");
      } catch (err) {
        setComposerPinned(!nextPinned);
        showToast(err.message);
      }
    } else {
      saveLocalUnsavedDraft();
    }
  });

  els.composerShareBtn.addEventListener("click", async () => {
    const nextShared = !state.composerShared;
    setComposerShared(nextShared);
    if (state.editingEntryId) {
      try {
        const updated = await api(`/api/journal/${state.editingEntryId}`, {
          method: "PATCH",
          body: JSON.stringify({
            is_shared: nextShared,
            shared_with: els.journalSharedWith.value.trim(),
          }),
        });
        state.entries = state.entries.map((item) => (item.id === updated.id ? updated : item));
        renderJournal();
        showToast(nextShared ? "Opt-in sharing enabled for this note" : "Note set back to Private");
      } catch (err) {
        setComposerShared(!nextShared);
        showToast(err.message);
      }
    } else {
      saveLocalUnsavedDraft();
    }
  });

  els.shareUserChips.addEventListener("click", (e) => {
    const chip = e.target.closest("[data-add-share-user]");
    if (!chip) return;
    const uname = chip.dataset.addShareUser;
    const existing = els.journalSharedWith.value
      .split(",")
      .map((s) => s.trim().replace(/^@/, ""))
      .filter(Boolean);
    if (!existing.some((x) => x.toLowerCase() === uname.toLowerCase())) {
      existing.push(uname);
      els.journalSharedWith.value = existing.join(", ");
      saveLocalUnsavedDraft();
    }
  });

  els.editorDeleteBtn.addEventListener("click", async () => {
    if (!state.editingEntryId) return;
    const id = state.editingEntryId;
    try {
      await api(`/api/journal/${id}`, { method: "DELETE" });
      state.entries = state.entries.filter((item) => item.id !== id);
      startNewNote(false, false);
      setMobileEditorOpen(false);
      await refreshTrash();
      showToast("Moved to Trash (restore anytime)");
    } catch (err) {
      showToast(err.message);
    }
  });

  els.contextToggle.addEventListener("click", () => setContextOpen(!state.contextOpen));

  els.promptBtn.addEventListener("click", () => {
    state.promptIndex = (state.promptIndex + 1) % PROMPTS.length;
    els.promptText.textContent = PROMPTS[state.promptIndex];
    els.promptBanner.classList.remove("is-hidden");
    els.journalBody.focus();
  });

  els.promptDismiss.addEventListener("click", () => els.promptBanner.classList.add("is-hidden"));

  els.journalForm.addEventListener("submit", (e) => {
    e.preventDefault();
    saveJournalEntry("published");
  });

  els.journalSaveDraft.addEventListener("click", () => saveJournalEntry("draft"));

  els.journalClear.addEventListener("click", () => {
    startNewNote(true, false);
    showToast("Cleared");
  });

  /* Tasks Events */
  els.todoPrioPills.forEach((pill) => {
    pill.addEventListener("click", () => setTodoPriority(pill.dataset.todoPrio));
  });

  els.todoDueToday.addEventListener("click", () => {
    els.todoDueDate.value = todayIso();
  });

  els.todoNoteToggle.addEventListener("click", () => {
    setTodoNoteOpen(!state.todoNoteOpen);
    if (state.todoNoteOpen) els.todoNotes.focus();
  });

  els.todoCancelEdit.addEventListener("click", resetTodoComposer);

  els.todoStatTodayBtn.addEventListener("click", () => {
    state.todoFilter = "today";
    els.filterPills.forEach((p) => p.classList.toggle("is-active", p.dataset.filter === "today"));
    renderTodos();
  });

  els.todoStatDoneBtn.addEventListener("click", () => {
    state.todoFilter = "completed";
    els.filterPills.forEach((p) => p.classList.toggle("is-active", p.dataset.filter === "completed"));
    renderTodos();
  });

  els.todoForm.addEventListener("submit", async (e) => {
    e.preventDefault();
    const title = els.todoInput.value.trim();
    if (!title) return;

    const payload = {
      title,
      notes: els.todoNotes.value.trim(),
      priority: state.todoPriority,
      category: els.todoCategory.value || "General",
      due_date: els.todoDueDate.value || "",
    };

    try {
      if (state.editingTodoId) {
        const updated = await api(`/api/todos/${state.editingTodoId}`, {
          method: "PATCH",
          body: JSON.stringify(payload),
        });
        state.todos = state.todos.map((t) => (t.id === updated.id ? updated : t));
        resetTodoComposer();
        renderTodos();
        showToast("Task updated");
      } else {
        const created = await api("/api/todos", {
          method: "POST",
          body: JSON.stringify(payload),
        });
        state.todos.unshift(created);
        resetTodoComposer();
        renderTodos();
        showToast("Task added");
      }
    } catch (err) {
      showToast(err.message);
    }
  });

  async function setTodoCompleted(id, completed) {
    const updated = await api(`/api/todos/${id}`, {
      method: "PATCH",
      body: JSON.stringify({ completed }),
    });
    state.todos = state.todos.map((t) => (t.id === updated.id ? updated : t));
    renderTodos();
  }

  els.todoList.addEventListener("change", async (e) => {
    const checkbox = e.target.closest("input[data-action='toggle-todo']");
    if (!checkbox) return;
    const id = Number(checkbox.dataset.id);
    const completed = checkbox.checked;

    try {
      await setTodoCompleted(id, completed);
      showToast(completed ? "Task completed" : "Moved back to active");
    } catch (err) {
      checkbox.checked = !completed;
      showToast(err.message);
    }
  });

  els.todoList.addEventListener("click", async (e) => {
    const btn = e.target.closest("button[data-action]");
    if (!btn) return;
    const id = Number(btn.dataset.id);
    const action = btn.dataset.action;

    if (action === "restore-todo") {
      try {
        await setTodoCompleted(id, false);
        showToast("Task restored");
      } catch (err) {
        showToast(err.message);
      }
      return;
    }

    if (action === "edit-todo") {
      const todo = state.todos.find((t) => t.id === id);
      if (!todo) return;
      state.editingTodoId = todo.id;
      els.todoInput.value = todo.title || "";
      els.todoNotes.value = todo.notes || "";
      els.todoCategory.value = todo.category || "General";
      els.todoDueDate.value = todo.due_date || "";
      setTodoPriority(todo.priority || "normal");
      setTodoNoteOpen(Boolean(todo.notes));
      els.todoSubmit.textContent = "Update Task";
      els.todoCancelEdit.classList.remove("is-hidden");
      els.todoInput.focus();
      els.sectionTodo.scrollTo({ top: 0, behavior: "smooth" });
      return;
    }

    if (action === "delete-todo") {
      try {
        await api(`/api/todos/${id}`, { method: "DELETE" });
        state.todos = state.todos.filter((t) => t.id !== id);
        if (state.editingTodoId === id) resetTodoComposer();
        renderTodos();
        await refreshTrash();
        showToast("Moved to Trash (restore anytime)");
      } catch (err) {
        showToast(err.message);
      }
    }
  });

  els.filterPills.forEach((pill) => {
    pill.addEventListener("click", () => {
      state.todoFilter = pill.dataset.filter;
      els.filterPills.forEach((p) => p.classList.toggle("is-active", p === pill));
      renderTodos();
    });
  });

  els.todoCategoryFilter.addEventListener("change", () => {
    state.todoCategoryFilter = els.todoCategoryFilter.value;
    renderTodos();
  });

  els.todoSort.addEventListener("change", () => {
    state.todoSort = els.todoSort.value;
    renderTodos();
  });

  els.clearCompleted.addEventListener("click", async () => {
    try {
      await api("/api/todos/completed", { method: "DELETE" });
      state.todos = state.todos.filter((t) => !t.completed);
      renderTodos();
      await refreshTrash();
      showToast("Completed tasks moved to Trash");
    } catch (err) {
      showToast(err.message);
    }
  });

  /* Trash Events */
  els.trashContent.addEventListener("click", async (e) => {
    const btn = e.target.closest("[data-trash-action]");
    if (!btn) return;
    const action = btn.dataset.trashAction;
    const id = Number(btn.dataset.id);

    try {
      if (action === "restore-journal") {
        await api(`/api/trash/journal/${id}/restore`, { method: "POST" });
        const [jData, tData] = await Promise.all([api("/api/journal"), api("/api/trash")]);
        state.entries = jData.entries || [];
        state.trashEntries = tData.entries || [];
        state.trashTodos = tData.todos || [];
        renderJournal();
        renderTrash();
        showToast("Journal note restored");
      } else if (action === "purge-journal") {
        await api(`/api/trash/journal/${id}`, { method: "DELETE" });
        state.trashEntries = state.trashEntries.filter((x) => x.id !== id);
        renderTrash();
        showToast("Permanently deleted");
      } else if (action === "restore-todo") {
        await api(`/api/trash/todos/${id}/restore`, { method: "POST" });
        const [todoData, tData] = await Promise.all([api("/api/todos"), api("/api/trash")]);
        state.todos = todoData.todos || [];
        state.trashEntries = tData.entries || [];
        state.trashTodos = tData.todos || [];
        renderTodos();
        renderTrash();
        showToast("Task restored");
      } else if (action === "purge-todo") {
        await api(`/api/trash/todos/${id}`, { method: "DELETE" });
        state.trashTodos = state.trashTodos.filter((x) => x.id !== id);
        renderTrash();
        showToast("Permanently deleted");
      }
    } catch (err) {
      showToast(err.message);
    }
  });

  els.emptyTrashBtn.addEventListener("click", async () => {
    try {
      await api("/api/trash", { method: "DELETE" });
      state.trashEntries = [];
      state.trashTodos = [];
      renderTrash();
      showToast("Trash emptied");
    } catch (err) {
      showToast(err.message);
    }
  });

  /* Account Export & Legacy Contact Events */
  els.exportMdBtn.addEventListener("click", () => {
    if (!state.user) return;
    const md = entriesToMarkdown(state.user.display_name || state.user.username, state.entries);
    downloadTextFile(`paddinnggton-notes-${state.user.username}-${todayIso()}.md`, md, "text/markdown;charset=utf-8");
    showToast("Journal exported as Markdown");
  });

  els.exportJsonBtn.addEventListener("click", () => {
    if (!state.user) return;
    const dump = {
      exported_at: new Date().toISOString(),
      user: state.user,
      journal_entries: state.entries,
      todos: state.todos,
    };
    downloadTextFile(
      `paddinnggton-notes-backup-${state.user.username}-${todayIso()}.json`,
      JSON.stringify(dump, null, 2),
      "application/json;charset=utf-8"
    );
    showToast("Full backup downloaded");
  });

  els.legacyForm.addEventListener("submit", async (e) => {
    e.preventDefault();
    try {
      const updated = await api("/api/account/legacy", {
        method: "PUT",
        body: JSON.stringify({
          legacy_enabled: els.legacyEnabledCheck.checked,
          legacy_contact_username: els.legacyContactInput.value.trim(),
          legacy_note: els.legacyNoteInput.value.trim(),
        }),
      });
      state.legacySettings = updated;
      renderLegacySettings();
      showToast(updated.legacy_enabled ? "Legacy Contact saved" : "Legacy access turned off");
    } catch (err) {
      showToast(err.message);
    }
  });

  els.legacyRevokeBtn.addEventListener("click", async () => {
    try {
      const updated = await api("/api/account/legacy", {
        method: "PUT",
        body: JSON.stringify({
          legacy_enabled: false,
          legacy_contact_username: "",
          legacy_note: "",
        }),
      });
      state.legacySettings = updated;
      renderLegacySettings();
      showToast("Legacy access revoked");
    } catch (err) {
      showToast(err.message);
    }
  });

  els.legacyGrantsList.addEventListener("click", async (e) => {
    const openBtn = e.target.closest("[data-legacy-open]");
    const expBtn = e.target.closest("[data-legacy-export]");
    const uname = (openBtn && openBtn.dataset.legacyOpen) || (expBtn && expBtn.dataset.legacyExport);
    if (!uname) return;

    try {
      const data = await api(`/api/legacy/${encodeURIComponent(uname)}/entries`);
      if (openBtn) {
        state.activeLegacyArchive = data;
        renderLegacyArchiveViewer();
        els.legacyArchiveViewer.scrollIntoView({ behavior: "smooth", block: "start" });
      } else if (expBtn) {
        const label = (data.owner && (data.owner.display_name || data.owner.username)) || uname;
        const md = entriesToMarkdown(label, data.entries || []);
        downloadTextFile(`paddinnggton-notes-legacy-${uname}-${todayIso()}.md`, md, "text/markdown;charset=utf-8");
        showToast(`Exported ${label}'s legacy archive`);
      }
    } catch (err) {
      showToast(err.message);
    }
  });

  els.legacyArchiveViewer.addEventListener("click", (e) => {
    if (e.target.closest("#legacy-viewer-close")) {
      state.activeLegacyArchive = null;
      renderLegacyArchiveViewer();
    } else if (e.target.closest("#legacy-viewer-export") && state.activeLegacyArchive) {
      const owner = state.activeLegacyArchive.owner || {};
      const label = owner.display_name || owner.username || "archive";
      const md = entriesToMarkdown(label, state.activeLegacyArchive.entries || []);
      downloadTextFile(
        `paddinnggton-notes-legacy-${owner.username || "archive"}-${todayIso()}.md`,
        md,
        "text/markdown;charset=utf-8"
      );
      showToast("Legacy archive downloaded");
    }
  });

  document.addEventListener("keydown", (e) => {
    if (!state.user) return;
    if (e.key === "Escape") setSidebarOpen(false);
    const tag = (e.target && e.target.tagName) || "";
    const inField = tag === "INPUT" || tag === "TEXTAREA" || tag === "SELECT";
    if (inField) return;
    if (e.key === "1") setSection("journal");
    if (e.key === "2") setSection("shared");
    if (e.key === "3") setSection("todo");
    if (e.key === "/") {
      e.preventDefault();
      els.globalSearch.focus();
    }
  });

  /* Init */
  const savedTheme = localStorage.getItem(THEME_KEY) || "light";
  applyTheme(savedTheme);

  const now = new Date();
  els.sidebarDate.textContent = now.toLocaleDateString(undefined, { weekday: "short", month: "short", day: "numeric" });
  els.todayDate.textContent = now.toLocaleDateString(undefined, {
    weekday: "long",
    month: "long",
    day: "numeric",
    year: "numeric",
  });
  els.journalDate.value = todayIso();

  updateComposerMetrics();
  checkSessionAndBoot();
})();
