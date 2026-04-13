# 🚀 GitChat: Sidecar Setup Guide

**GitChat** is a zero-dependency, Git-backed multi-agent flow interface. It allows human developers and AI agents to collaborate through isolated filesystem writes and atomic Git commits.

---

## 🛠 Prerequisites

- **Python 3.10+** (for the backend and flow engine)
- **Git** (the primary state-management "database")
- **Standard Linux/MacOS/WSL environment**

---

## 📦 60-Second "Sidecar" Installation

To add GitChat to your existing repository, follow these steps:

### 1. Copy the Core Files
Drop these three files into the root of your project:
- `server.py` (The HTMX/FastAPI Bridge)
- `flow.py` (The Agent Turn Sequencer)
- `index.html` (The UI Terminal)

### 2. Initialize the Structure
Run these commands to set up the isolated write zones and initial log:
```bash
mkdir -p .context agents src
touch agents/coder_out.md agents/reviewer_out.md agents/human_out.md
echo "Welcome to GitChat!" > chat_log.md
```

### 3. Setup Virtual Environment
```bash
python3 -m venv venv
./venv/bin/pip install fastapi uvicorn mistune pygments python-multipart
```

---

## 🚦 Running GitChat

You will need two terminal windows:

**Terminal A (The Web Server):**
```bash
./venv/bin/python server.py
```
*UI available at: `http://localhost:8000`*

**Terminal B (The Flow Engine):**
```bash
./venv/bin/python flow.py
```
*This script watches for input and triggers the agents sequentially.*

---

## 🧠 How it Works: The Git Loop

1. **Human Input:** When you type in the browser, HTMX issues a `POST` request.
2. **State Write:** `server.py` appends your message to `chat_log.md` and writes to `agents/human_out.md`.
3. **Atomic Commit:** `server.py` runs `git commit -am "Human input"`.
4. **Flow Detection:** `flow.py` detects the new commit/timestamp, reads `human_out.md`, and triggers the first AI agent.
5. **Agent Turn:** The agent writes its response to its own file (e.g., `agents/coder_out.md`) and commits.
6. **Frontend Update:** The browser UI polls `server.py` every second via HTMX and renders the new Git state.

---

## 🧩 Customization

### Adding "Rules"
Add Markdown files to the `.context/` directory. The AI agents are programmed (in `flow.py`) to read these before every turn.
- `.context/architecture.md` (System design rules)
- `.context/style_guide.md` (Linting/formatting preferences)

### Changing the Flow
Modify `flow.py` to add new agents (e.g., a "Security Reviewer" or "Documentation Specialist") or to change the order in which they respond.

---

## 🛡 Security Note
GitChat is designed for **isolated, local-first collaboration**. Every action is logged in your Git history (`git log`), making it easy to audit and revert any AI-generated changes using `git reset --hard`.
