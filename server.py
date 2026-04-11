import os
import subprocess
from fastapi import FastAPI, Form, Request
from fastapi.responses import HTMLResponse, FileResponse
import mistune
from pygments import highlight
from pygments.lexers import get_lexer_by_name
from pygments.formatters import html

app = FastAPI()

# Markdown renderer with syntax highlighting
class HighlightRenderer(mistune.HTMLRenderer):
    def block_code(self, code, lang=None):
        if lang:
            lexer = get_lexer_by_name(lang, stripall=True)
            formatter = html.HtmlFormatter()
            return highlight(code, lexer, formatter)
        return '<pre><code>' + mistune.escape(code) + '</code></pre>'

markdown = mistune.create_markdown(renderer=HighlightRenderer())

CHAT_LOG_PATH = "chat_log.md"
HUMAN_OUT_PATH = "agents/human_out.md"

@app.get("/")
async def get_index():
    return FileResponse("index.html")

@app.get("/api/chat")
async def get_chat():
    if not os.path.exists(CHAT_LOG_PATH):
        return HTMLResponse("<p>No logs yet.</p>")
    
    with open(CHAT_LOG_PATH, "r") as f:
        content = f.read()
    
    # Simple parsing: divide content by lines or blocks for styling
    # In a real app, you might want more robust splitting per agent turn
    html_content = markdown(content)
    
    # Wrap in tailwind styling for agent labels
    # This is a bit of a hack: post-processing the HTML
    html_content = html_content.replace("<strong>User:</strong>", '<span class="text-cyan-400 font-bold uppercase tracking-tighter">Human:</span>')
    html_content = html_content.replace("<strong>Coder:</strong>", '<span class="text-orange-400 font-bold uppercase tracking-tighter">Coder:</span>')
    html_content = html_content.replace("<strong>Reviewer:</strong>", '<span class="text-green-400 font-bold uppercase tracking-tighter">Reviewer:</span>')

    return HTMLResponse(html_content)

@app.post("/api/human_input")
async def post_human_input(user_message: str = Form(...)):
    # 1. Update chat_log.md
    with open(CHAT_LOG_PATH, "a") as f:
        f.write(f"\n\n**User:** {user_message}\n")
    
    # 2. Update human_out.md
    with open(HUMAN_OUT_PATH, "w") as f:
        f.write(user_message)
    
    # 3. Git commit
    try:
        subprocess.run(["git", "add", "."], check=True)
        subprocess.run(["git", "commit", "-m", f"Human input: {user_message[:30]}..."], check=True)
    except subprocess.CalledProcessError as e:
        print(f"Git commit failed: {e}")
        
    return HTMLResponse("")

if __name__ == "__main__":
    import uvicorn
    uvicorn.run(app, host="0.0.0.0", port=8000)
