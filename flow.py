import time
import os
import subprocess

CHAT_LOG_PATH = "chat_log.md"
AGENT_CODER_OUT = "agents/coder_out.md"
AGENT_REVIEWER_OUT = "agents/reviewer_out.md"
HUMAN_OUT_PATH = "agents/human_out.md"

def git_commit(message):
    subprocess.run(["git", "add", "."], check=True)
    subprocess.run(["git", "commit", "-m", message], check=True)

def append_to_log(agent_name, message):
    with open(CHAT_LOG_PATH, "a") as f:
        f.write(f"\n\n**{agent_name}:** {message}\n")

def run_agent_coder(prompt):
    print("Coder is thinking...")
    time.sleep(2)  # Simulate latency
    response = f"I have processed your request: '{prompt}'. I'll start by implementing a basic skeleton in `src/app.py`."
    
    with open(AGENT_CODER_OUT, "w") as f:
        f.write(response)
    
    append_to_log("Coder", response)
    git_commit("Coder response added")
    return response

def run_agent_reviewer(coder_response):
    print("Reviewer is thinking...")
    time.sleep(1.5)
    response = f"The coder's plan to implement `src/app.py` looks solid. I recommend adding error handling for the Git operations."
    
    with open(AGENT_REVIEWER_OUT, "w") as f:
        f.write(response)
    
    append_to_log("Reviewer", response)
    git_commit("Reviewer response added")
    return response

def main():
    print("Flow engine started. Watching for human input...")
    last_mtime = 0
    if os.path.exists(HUMAN_OUT_PATH):
        last_mtime = os.path.getmtime(HUMAN_OUT_PATH)

    while True:
        try:
            if os.path.exists(HUMAN_OUT_PATH):
                current_mtime = os.path.getmtime(HUMAN_OUT_PATH)
                if current_mtime > last_mtime:
                    last_mtime = current_mtime
                    with open(HUMAN_OUT_PATH, "r") as f:
                        prompt = f.read().strip()
                    
                    if prompt:
                        print(f"Detected new human input: {prompt}")
                        coder_res = run_agent_coder(prompt)
                        run_agent_reviewer(coder_res)
                        print("Flow turn complete. Waiting for next input...")
            
            time.sleep(1)
        except KeyboardInterrupt:
            break
        except Exception as e:
            print(f"Error in flow: {e}")
            time.sleep(5)

if __name__ == "__main__":
    main()
