#include <httplib.h>
#include <git2.h>
#include <sqlite3.h>
#include <nlohmann/json.hpp>
#include <iostream>
#include <string>
#include <vector>
#include <ctime>

using json = nlohmann::json;

sqlite3* db;

std::string time_ago(int64_t timestamp) {
    time_t now = time(nullptr);
    double seconds = difftime(now, (time_t)timestamp);
    if (seconds < 60) return std::to_string((int)seconds) + "s ago";
    if (seconds < 3600) return std::to_string((int)(seconds / 60)) + "m ago";
    if (seconds < 86400) return std::to_string((int)(seconds / 3600)) + "h ago";
    return std::to_string((int)(seconds / 86400)) + "d ago";
}

std::string get_trailer(const std::string& message, const std::string& key) {
    std::string search_key = key + ":";
    // Look for key at start of line or after newline
    size_t pos = message.find("\n" + search_key);
    if (pos == std::string::npos) {
        if (message.substr(0, search_key.length()) == search_key) pos = 0;
        else return "";
    } else {
        pos += 1; // skip the newline
    }

    size_t line_end = message.find("\n", pos);
    std::string line = (line_end == std::string::npos) ? message.substr(pos) : message.substr(pos, line_end - pos);
    
    std::string val = line.substr(search_key.length());
    // Trim whitespace
    val.erase(0, val.find_first_not_of(" \t\r"));
    val.erase(val.find_last_not_of(" \t\r") + 1);
    return val;
}

void init_db() {
    sqlite3_open("gitchat.db", &db);
    const char* sql_commits = "CREATE TABLE IF NOT EXISTS Commits ("
                              "hash TEXT PRIMARY KEY, "
                              "parent_hash TEXT, "
                              "author_name TEXT, "
                              "author_email TEXT, "
                              "author_date INTEGER, "
                              "message TEXT, "
                              "type TEXT, "
                              "target_hash TEXT, "
                              "value INTEGER, "
                              "votes INTEGER DEFAULT 0"
                              ");";
    sqlite3_exec(db, sql_commits, nullptr, nullptr, nullptr);

    const char* sql_branches = "CREATE TABLE IF NOT EXISTS BranchCommits ("
                               "branch TEXT, "
                               "hash TEXT, "
                               "PRIMARY KEY (branch, hash)"
                               ");";
    sqlite3_exec(db, sql_branches, nullptr, nullptr, nullptr);
}

void sync_git_to_db(const std::string& repo_path) {
    git_repository* repo = nullptr;
    if (git_repository_open(&repo, repo_path.c_str()) != 0) {
        std::cerr << "Failed to open git repo at " << repo_path << "\n";
        return;
    }

    git_branch_iterator* iter;
    if (git_branch_iterator_new(&iter, repo, GIT_BRANCH_LOCAL) == 0) {
        git_reference* ref;
        git_branch_t type;
        while (git_branch_next(&ref, &type, iter) == 0) {
            const char* branch_name;
            git_branch_name(&branch_name, ref);
            
            git_revwalk* walker;
            git_revwalk_new(&walker, repo);
            git_revwalk_push_ref(walker, git_reference_name(ref));

            git_oid oid;
            while (git_revwalk_next(&oid, walker) == 0) {
                git_commit* commit;
                if (git_commit_lookup(&commit, repo, &oid) == 0) {
                    char hash_str[GIT_OID_HEXSZ + 1];
                    git_oid_tostr(hash_str, sizeof(hash_str), &oid);

                    const char* msg = git_commit_message(commit);
                    const git_signature* author = git_commit_author(commit);

                    std::string parent_hash_str = "";
                    const git_oid* parent_oid = git_commit_parent_id(commit, 0);
                    if (parent_oid) {
                        char p_hash[GIT_OID_HEXSZ + 1];
                        git_oid_tostr(p_hash, sizeof(p_hash), parent_oid);
                        parent_hash_str = p_hash;
                    }

                    std::string msg_str = msg;
                    std::string c_type = get_trailer(msg_str, "Type");
                    std::string c_target = get_trailer(msg_str, "Target");
                    std::string c_value_str = get_trailer(msg_str, "Value");
                    int c_value = c_value_str.empty() ? 0 : std::stoi(c_value_str);

                    // Insert Commit
                    std::string sql = "INSERT OR IGNORE INTO Commits (hash, parent_hash, author_name, author_email, author_date, message, type, target_hash, value) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?);";
                    sqlite3_stmt* stmt;
                    sqlite3_prepare_v2(db, sql.c_str(), -1, &stmt, nullptr);
                    sqlite3_bind_text(stmt, 1, hash_str, -1, SQLITE_TRANSIENT);
                    sqlite3_bind_text(stmt, 2, parent_hash_str.c_str(), -1, SQLITE_TRANSIENT);
                    sqlite3_bind_text(stmt, 3, author->name, -1, SQLITE_TRANSIENT);
                    sqlite3_bind_text(stmt, 4, author->email, -1, SQLITE_TRANSIENT);
                    sqlite3_bind_int64(stmt, 5, git_commit_time(commit));
                    sqlite3_bind_text(stmt, 6, msg, -1, SQLITE_TRANSIENT);
                    sqlite3_bind_text(stmt, 7, c_type.c_str(), -1, SQLITE_TRANSIENT);
                    sqlite3_bind_text(stmt, 8, c_target.c_str(), -1, SQLITE_TRANSIENT);
                    sqlite3_bind_int(stmt, 9, c_value);
                    sqlite3_step(stmt);
                    sqlite3_finalize(stmt);

                    // If it's a vote, update the target commit's vote count
                    if (c_type == "vote" && !c_target.empty()) {
                        std::string sql_vote = "UPDATE Commits SET votes = votes + ? WHERE hash = ?;";
                        sqlite3_stmt* stmt_vote;
                        sqlite3_prepare_v2(db, sql_vote.c_str(), -1, &stmt_vote, nullptr);
                        sqlite3_bind_int(stmt_vote, 1, c_value);
                        sqlite3_bind_text(stmt_vote, 2, c_target.c_str(), -1, SQLITE_TRANSIENT);
                        sqlite3_step(stmt_vote);
                        sqlite3_finalize(stmt_vote);
                    }

                    // Insert Branch Mapping
                    std::string sql_map = "INSERT OR IGNORE INTO BranchCommits (branch, hash) VALUES (?, ?);";
                    sqlite3_stmt* stmt_map;
                    sqlite3_prepare_v2(db, sql_map.c_str(), -1, &stmt_map, nullptr);
                    sqlite3_bind_text(stmt_map, 1, branch_name, -1, SQLITE_TRANSIENT);
                    sqlite3_bind_text(stmt_map, 2, hash_str, -1, SQLITE_TRANSIENT);
                    sqlite3_step(stmt_map);
                    sqlite3_finalize(stmt_map);

                    git_commit_free(commit);
                }
            }
            git_revwalk_free(walker);
            git_reference_free(ref);
        }
        git_branch_iterator_free(iter);
    }
    git_repository_free(repo);
}

int main() {
    git_libgit2_init();
    init_db();
    sync_git_to_db("/home/aaron-ma/gitchat/dummy_repo"); // Sync dummy repository

    httplib::Server svr;

    svr.Get("/api/branches", [](const httplib::Request& req, httplib::Response& res) {
        json j = json::array();
        const char* sql = "SELECT DISTINCT branch FROM BranchCommits ORDER BY branch;";
        sqlite3_stmt* stmt;
        if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) == SQLITE_OK) {
            while (sqlite3_step(stmt) == SQLITE_ROW) {
                j.push_back(reinterpret_cast<const char*>(sqlite3_column_text(stmt, 0)));
            }
        }
        sqlite3_finalize(stmt);
        res.set_content(j.dump(), "application/json");
        res.set_header("Access-Control-Allow-Origin", "*");
    });

    svr.Get("/api/state", [](const httplib::Request& req, httplib::Response& res) {
        std::string branch = req.has_param("branch") ? req.get_param_value("branch") : "master";
        json j = json::array();
        const char* sql = "SELECT c.hash, c.parent_hash, c.author_name, c.message, c.author_date, c.votes, c.type, c.target_hash, c.value FROM Commits c "
                          "JOIN BranchCommits bc ON c.hash = bc.hash "
                          "WHERE bc.branch = ?;";
        sqlite3_stmt* stmt;
        if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) == SQLITE_OK) {
            sqlite3_bind_text(stmt, 1, branch.c_str(), -1, SQLITE_TRANSIENT);
            while (sqlite3_step(stmt) == SQLITE_ROW) {
                json commit;
                commit["hash"] = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 0));
                commit["parent_hash"] = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
                commit["author"] = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 2));
                commit["message"] = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 3));
                commit["time_ago"] = time_ago(sqlite3_column_int64(stmt, 4));
                commit["votes"] = sqlite3_column_int(stmt, 5);
                commit["type"] = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 6));
                commit["target_hash"] = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 7));
                commit["value"] = sqlite3_column_int(stmt, 8);
                j.push_back(commit);
            }
        }
        sqlite3_finalize(stmt);
        res.set_content(j.dump(), "application/json");
        res.set_header("Access-Control-Allow-Origin", "*");
    });

    svr.Post("/api/commit", [](const httplib::Request& req, httplib::Response& res) {
        try {
            json j = json::parse(req.body);
            std::string author = j.value("author", "Human");
            std::string message = j.value("message", "Empty commit");
            std::string branch = j.value("branch", "master");

            std::string cmd = "cd /home/aaron-ma/gitchat/dummy_repo && "
                              "git checkout " + branch + " 2>/dev/null || git checkout -b " + branch + " && "
                              "echo 'New Post' >> chat_log.md && git add chat_log.md && "
                              "git commit -m \"" + message + "\" --author=\"" + author + " <" + author + "@gitchat.local>\"";
            std::system(cmd.c_str());

            sync_git_to_db("/home/aaron-ma/gitchat/dummy_repo"); // Re-sync

            res.set_content("{\"status\": \"ok\"}", "application/json");
        } catch (...) {
            res.status = 400;
            res.set_content("{\"status\": \"error\"}", "application/json");
        }
        res.set_header("Access-Control-Allow-Origin", "*");
    });

    std::cout << "Starting C++ Server on port 8000...\n";
    svr.listen("0.0.0.0", 8000);

    sqlite3_close(db);
    git_libgit2_shutdown();
    return 0;
}
