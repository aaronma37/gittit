#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"
#include <GLFW/glfw3.h>
#include <vector>
#include <string>
#include <map>
#include <thread>
#include <mutex>
#include <httplib.h>
#include <nlohmann/json.hpp>

// Include ImGui Markdown
#include "imgui_markdown.h"

#include "IconsFontAwesome6.h"

using json = nlohmann::json;

struct Comment {
    std::string hash;
    std::string author;
    std::string text;
    std::vector<Comment> replies;
};

struct Post {
    std::string hash;
    std::string branch;
    std::string author;
    std::string title;
    std::string text;
    std::string time_ago;
    std::string comments_count;
    std::string score;
    int votes;
    std::vector<Comment> comments;
};

std::vector<Post> g_posts;
std::mutex g_posts_mutex;
std::vector<std::string> g_branches;
std::mutex g_branches_mutex;
std::string g_current_branch = "master";
bool g_running = true;

std::map<std::string, GLuint> texture_cache;

bool LoadTexture(const std::string& filename) {
    if (texture_cache.count(filename)) return true;
    int w, h, channels;
    unsigned char* data = stbi_load(filename.c_str(), &w, &h, &channels, 4);
    if (!data) return false;
    GLuint tex; 
    glGenTextures(1, &tex); 
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, data);
    stbi_image_free(data);
    texture_cache[filename] = tex;
    return true;
}

struct RawCommit {
    std::string hash;
    std::string parent_hash;
    std::string author;
    std::string message;
    std::string time_ago;
    std::string type;
    std::string target_hash;
    int value;
    int votes;
};

std::vector<Comment> BuildComments(const std::string& target_hash, const std::vector<RawCommit>& all_commits) {
    std::vector<Comment> result;
    for (const auto& c : all_commits) {
        if (c.type == "comment" && c.target_hash == target_hash) {
            Comment cmt;
            cmt.hash = c.hash;
            cmt.author = c.author;
            cmt.text = c.message; 
            cmt.replies = BuildComments(c.hash, all_commits);
            result.push_back(cmt);
        }
    }
    return result;
}

int CountComments(const std::vector<Comment>& comments) {
    int count = comments.size();
    for (const auto& c : comments) {
        count += CountComments(c.replies);
    }
    return count;
}

void FetchDataThread() {
    httplib::Client cli("http://127.0.0.1:8000");
    while (g_running) {
        std::string branch_q;
        {
            std::lock_guard<std::mutex> lock(g_branches_mutex);
            branch_q = g_current_branch;
        }
        
        if (auto res = cli.Get("/api/state?branch=" + branch_q)) {
            if (res->status == 200) {
                try {
                    json j = json::parse(res->body);
                    std::vector<RawCommit> all_commits;
                    for (auto& item : j) {
                        RawCommit rc;
                        rc.hash = item.value("hash", "");
                        rc.parent_hash = item.value("parent_hash", "");
                        rc.author = item.value("author", "");
                        rc.message = item.value("message", "");
                        rc.time_ago = item.value("time_ago", "recently");
                        rc.type = item.value("type", "post");
                        rc.target_hash = item.value("target_hash", "");
                        rc.value = item.value("value", 0);
                        rc.votes = item.value("votes", 0);
                        all_commits.push_back(rc);
                    }

                    std::vector<Post> fetched;
                    for (const auto& c : all_commits) {
                        if (c.type == "post") {
                            Post p;
                            p.hash = c.hash;
                            p.author = c.author;
                            p.title = c.message.substr(0, c.message.find("\n"));
                            p.text = c.message;
                            p.time_ago = c.time_ago;
                            p.score = std::to_string(c.votes);
                            p.branch = branch_q;
                            p.votes = c.votes;
                            p.comments = BuildComments(c.hash, all_commits);
                            p.comments_count = std::to_string(CountComments(p.comments));
                            fetched.push_back(p);
                        }
                    }

                    {
                        std::lock_guard<std::mutex> lock(g_posts_mutex);
                        g_posts = fetched;
                    }
                } catch (...) {}
            }
        }

        if (auto res = cli.Get("/api/branches")) {
            if (res->status == 200) {
                try {
                    json j = json::parse(res->body);
                    std::vector<std::string> fetched_branches;
                    for (auto& b : j) fetched_branches.push_back(b);
                    {
                        std::lock_guard<std::mutex> lock(g_branches_mutex);
                        g_branches = fetched_branches;
                    }
                } catch (...) {}
            }
        }

        std::this_thread::sleep_for(std::chrono::seconds(2));
    }
}

// Markdown helper setup
void LinkCallback(ImGui::MarkdownLinkCallbackData data_) {}
void FormatCallback(const ImGui::MarkdownFormatInfo& markdownFormatInfo_, bool start_) {
    ImGui::defaultMarkdownFormatCallback(markdownFormatInfo_, start_);
}
ImGui::MarkdownConfig mdConfig;

void RenderMarkdown(const std::string& markdown_) {
    ImGui::PushTextWrapPos(ImGui::GetCursorPos().x + ImGui::GetContentRegionAvail().x);
    ImGui::Markdown(markdown_.c_str(), markdown_.length(), mdConfig);
    ImGui::PopTextWrapPos();
}

void ApplyStyle() {
    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowPadding = ImVec2(8.0f, 8.0f);
    style.WindowRounding = 0.0f;
    style.ChildRounding = 6.0f;
    style.FramePadding = ImVec2(8.0f, 4.0f);
    style.FrameRounding = 4.0f;
    style.ItemSpacing = ImVec2(8.0f, 8.0f);
    style.ScrollbarSize = 12.0f;
    style.ScrollbarRounding = 6.0f;
    
    ImVec4* colors = style.Colors;
    colors[ImGuiCol_Text]                   = ImVec4(0.90f, 0.90f, 0.90f, 1.00f);
    colors[ImGuiCol_TextDisabled]           = ImVec4(0.50f, 0.50f, 0.50f, 1.00f);
    colors[ImGuiCol_WindowBg]               = ImVec4(0.08f, 0.08f, 0.08f, 1.00f);
    colors[ImGuiCol_ChildBg]                = ImVec4(0.12f, 0.12f, 0.12f, 1.00f);
    colors[ImGuiCol_PopupBg]                = ImVec4(0.08f, 0.08f, 0.08f, 0.94f);
    colors[ImGuiCol_Border]                 = ImVec4(0.20f, 0.20f, 0.20f, 1.00f);
    colors[ImGuiCol_BorderShadow]           = ImVec4(0.00f, 0.00f, 0.00f, 0.00f);
    colors[ImGuiCol_FrameBg]                = ImVec4(0.15f, 0.15f, 0.15f, 1.00f);
    colors[ImGuiCol_FrameBgHovered]         = ImVec4(0.20f, 0.20f, 0.20f, 1.00f);
    colors[ImGuiCol_FrameBgActive]          = ImVec4(0.25f, 0.25f, 0.25f, 1.00f);
    colors[ImGuiCol_TitleBg]                = ImVec4(0.08f, 0.08f, 0.08f, 1.00f);
    colors[ImGuiCol_TitleBgActive]          = ImVec4(0.08f, 0.08f, 0.08f, 1.00f);
    colors[ImGuiCol_TitleBgCollapsed]       = ImVec4(0.08f, 0.08f, 0.08f, 1.00f);
    colors[ImGuiCol_ScrollbarBg]            = ImVec4(0.02f, 0.02f, 0.02f, 0.53f);
    colors[ImGuiCol_ScrollbarGrab]          = ImVec4(0.31f, 0.31f, 0.31f, 1.00f);
    colors[ImGuiCol_ScrollbarGrabHovered]   = ImVec4(0.41f, 0.41f, 0.41f, 1.00f);
    colors[ImGuiCol_ScrollbarGrabActive]    = ImVec4(0.51f, 0.51f, 0.51f, 1.00f);
    colors[ImGuiCol_Button]                 = ImVec4(0.15f, 0.15f, 0.15f, 1.00f);
    colors[ImGuiCol_ButtonHovered]          = ImVec4(0.20f, 0.20f, 0.20f, 1.00f);
    colors[ImGuiCol_ButtonActive]           = ImVec4(0.25f, 0.25f, 0.25f, 1.00f);
    colors[ImGuiCol_Header]                 = ImVec4(0.20f, 0.20f, 0.20f, 1.00f);
    colors[ImGuiCol_HeaderHovered]          = ImVec4(0.25f, 0.25f, 0.25f, 1.00f);
    colors[ImGuiCol_HeaderActive]           = ImVec4(0.30f, 0.30f, 0.30f, 1.00f);
    colors[ImGuiCol_Separator]              = ImVec4(0.20f, 0.20f, 0.20f, 1.00f);
    colors[ImGuiCol_SeparatorHovered]       = ImVec4(0.30f, 0.30f, 0.30f, 1.00f);
    colors[ImGuiCol_SeparatorActive]        = ImVec4(0.40f, 0.40f, 0.40f, 1.00f);
}

void DrawComment(const Comment& c, int depth) {
    float indent = depth * 15.0f;
    ImGui::Indent(indent);
    
    // Header
    ImGui::TextColored(ImVec4(0.8f, 0.4f, 0.4f, 1.0f), "v"); ImGui::SameLine();
    ImGui::TextColored(ImVec4(0.8f, 0.4f, 0.8f, 1.0f), "%s", c.author.c_str());
    
    // Body
    ImGui::TextWrapped("%s", c.text.c_str());
    
    // Tiny inline buttons
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(2, 1));
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0,0,0,0));
    if (ImGui::Button((ICON_FA_REPLY " Reply##" + c.hash).c_str())) {
        // Just as an example, we could set a global target hash to reply to
    }
    ImGui::SameLine();
    if (ImGui::Button((ICON_FA_CARET_UP "##" + c.hash).c_str())) {
        std::thread([h = c.hash, b = g_current_branch]() {
            httplib::Client cli("http://127.0.0.1:8000");
            std::string full_msg = "Upvoted comment\n\nType: vote\nTarget: " + h + "\nValue: 1";
            json j = {{"author", "EguiUser"}, {"message", full_msg}, {"branch", b}};
            cli.Post("/api/commit", j.dump(), "application/json");
        }).detach();
    }
    ImGui::PopStyleColor();
    ImGui::PopStyleVar();

    ImGui::Spacing();
    
    for (auto& rep : c.replies) {
        DrawComment(rep, depth + 1);
    }
    
    ImGui::Unindent(indent);
}

int main() {
    glfwInit();
    GLFWwindow* window = glfwCreateWindow(1280, 850, "GitChat Browser", NULL, NULL);
    glfwMakeContextCurrent(window);
    
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable; 
    
    ImFontConfig font_cfg;
    font_cfg.OversampleH = 2;
    font_cfg.OversampleV = 2;
    io.Fonts->AddFontFromFileTTF("/home/aaron-ma/gitchat/gui_cpp/assets/Roboto-Regular.ttf", 16.0f, &font_cfg);

    ImFontConfig icons_config;
    icons_config.MergeMode = true;
    icons_config.PixelSnapH = true;
    icons_config.GlyphMinAdvanceX = 16.0f;
    static const ImWchar icons_ranges[] = { ICON_MIN_FA, ICON_MAX_16_FA, 0 };
    io.Fonts->AddFontFromFileTTF("/home/aaron-ma/gitchat/gui_cpp/assets/fa-solid-900.ttf", 14.0f, &icons_config, icons_ranges);

    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init("#version 130");

    mdConfig.linkCallback = LinkCallback;
    mdConfig.formatCallback = FormatCallback;

    std::thread fetch_thread(FetchDataThread);

    int selected_post_idx = 0;

    while (!glfwWindowShouldClose(window)) {
        glfwPollEvents();
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        ApplyStyle();

        // Use a full-screen window for the precise layout
        ImGuiViewport* viewport = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(viewport->WorkPos);
        ImGui::SetNextWindowSize(viewport->WorkSize);
        ImGui::SetNextWindowViewport(viewport->ID);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
        ImGui::Begin("MainLayout", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoNavFocus | ImGuiWindowFlags_NoDocking);
        ImGui::PopStyleVar();

        // 1. Top Bar
        ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.14f, 0.14f, 0.14f, 1.0f));
        ImGui::BeginChild("TopBar", ImVec2(0, 48), false, ImGuiWindowFlags_NoScrollbar);
        
        ImGui::SetCursorPos(ImVec2(15, 12));
        ImGui::TextColored(ImVec4(1, 0.3f, 0.1f, 1), ICON_FA_CODE_BRANCH); ImGui::SameLine();
        ImGui::SetWindowFontScale(1.2f);
        ImGui::Text("GitChat");
        ImGui::SetWindowFontScale(1.0f);
        
        ImGui::SameLine(230);
        ImGui::SetCursorPosY(10);
        ImGui::PushItemWidth(450);
        char search_buf[128] = "";
        ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(0.1f, 0.1f, 0.1f, 1.0f));
        ImGui::InputTextWithHint("##Search", "Search repo...", search_buf, IM_ARRAYSIZE(search_buf));
        ImGui::PopStyleColor();
        ImGui::PopItemWidth();

        ImGui::SameLine(ImGui::GetWindowWidth() - 220);
        ImGui::SetCursorPosY(6);
        ImGui::TextColored(ImVec4(0.8f, 0.8f, 0.8f, 1.0f), ICON_FA_USER " u/EguiUser");
        ImGui::TextColored(ImVec4(0.6f, 0.6f, 0.6f, 1.0f), "Branch: %s", g_current_branch.c_str());
        ImGui::EndChild();
        ImGui::PopStyleColor();

        float col1_width = 210.0f;
        float col2_width = ImGui::GetWindowWidth() - col1_width;

        std::vector<Post> display_posts;
        {
            std::lock_guard<std::mutex> lock(g_posts_mutex);
            display_posts = g_posts;
        }

        // Left Sidebar
        ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.10f, 0.10f, 0.10f, 1.0f));
        ImGui::BeginChild("Sidebar", ImVec2(col1_width, 0), false);
        ImGui::Spacing();
        
        std::vector<std::string> local_branches;
        std::string local_current_branch;
        {
            std::lock_guard<std::mutex> lock(g_branches_mutex);
            local_branches = g_branches;
            local_current_branch = g_current_branch;
        }

        if (ImGui::TreeNodeEx("Branches", ImGuiTreeNodeFlags_DefaultOpen)) {
            std::map<std::string, std::vector<std::string>> grouped_branches;
            std::vector<std::string> flat_branches;

            for (const auto& br : local_branches) {
                if (br.empty()) continue;
                size_t first_slash = br.find('/');
                if (first_slash != std::string::npos && first_slash > 0) {
                    std::string group = br.substr(0, first_slash);
                    grouped_branches[group].push_back(br);
                } else {
                    flat_branches.push_back(br);
                }
            }

            // Render groups
            for (auto const& [group, branches] : grouped_branches) {
                if (ImGui::TreeNode(group.c_str())) {
                    for (const auto& br : branches) {
                        bool is_selected = (br == local_current_branch);
                        if (is_selected) ImGui::PushStyleColor(ImGuiCol_Header, ImVec4(0.2f, 0.35f, 0.35f, 1.0f));
                        
                        std::string label = " " + br.substr(group.length() + 1);
                        if (ImGui::Selectable(label.c_str(), is_selected)) {
                            std::lock_guard<std::mutex> lock(g_branches_mutex);
                            g_current_branch = br;
                            selected_post_idx = -1;
                        }
                        if (is_selected) ImGui::PopStyleColor();
                    }
                    ImGui::TreePop();
                }
            }

            // Render flat branches
            for (const auto& br : flat_branches) {
                bool is_selected = (br == local_current_branch);
                if (is_selected) ImGui::PushStyleColor(ImGuiCol_Header, ImVec4(0.2f, 0.35f, 0.35f, 1.0f));
                std::string label = " " + br;
                if (ImGui::Selectable(label.c_str(), is_selected)) {
                    std::lock_guard<std::mutex> lock(g_branches_mutex);
                    g_current_branch = br;
                    selected_post_idx = -1;
                }
                if (is_selected) ImGui::PopStyleColor();
            }
            ImGui::TreePop();
        }
        ImGui::EndChild();
        ImGui::PopStyleColor();

        ImGui::SameLine(0, 0);

        // Main Center Column
        ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.12f, 0.12f, 0.12f, 1.0f));
        ImGui::BeginChild("CenterColumn", ImVec2(col2_width, 0), true);
        
        if (selected_post_idx == -1) {
            // Create Post Form
            ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.09f, 0.09f, 0.09f, 1.0f));
            ImGui::BeginChild("CreatePost", ImVec2(0, 80), true);
            static char new_post_buf[512] = "";
            ImGui::PushItemWidth(-1);
            ImGui::InputTextMultiline("##NewPost", new_post_buf, IM_ARRAYSIZE(new_post_buf), ImVec2(-1, 35));
            ImGui::PopItemWidth();
            ImGui::SetCursorPosX(ImGui::GetWindowWidth() - 80);
            if (ImGui::Button("Commit", ImVec2(70, 0))) {
                std::string text = new_post_buf;
                std::string current_b = local_current_branch;
                if (!text.empty()) {
                    std::thread([text, current_b]() {
                        httplib::Client cli("http://127.0.0.1:8000");
                        std::string full_msg = text + "\n\nType: post\nTarget:\nValue: 0";
                        json j = {{"author", "EguiUser"}, {"message", full_msg}, {"branch", current_b}};
                        cli.Post("/api/commit", j.dump(), "application/json");
                    }).detach();
                    new_post_buf[0] = '\0';
                }
            }
            ImGui::EndChild();
            ImGui::PopStyleColor();
            ImGui::Spacing();

            for (size_t i = 0; i < display_posts.size(); ++i) {
                auto& p = display_posts[i];
                ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.2f, 0.2f, 0.2f, 1.0f));
                ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(10, 10));
                ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.09f, 0.09f, 0.09f, 1.0f));
                
                if (ImGui::BeginChild(("Post" + std::to_string(i)).c_str(), ImVec2(0, 100), true)) {
                    if (ImGui::IsWindowHovered() && ImGui::IsMouseClicked(0)) selected_post_idx = i;
                    
                    ImGui::BeginGroup();
                    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + 8);
                    ImGui::TextColored(ImVec4(0.5f, 0.5f, 0.5f, 1), ICON_FA_CARET_UP);
                    ImGui::Text("%s", p.score.c_str());
                    ImGui::EndGroup();
                    ImGui::SameLine(50);
                    
                    ImVec4 thumb_color = (i%2 == 0) ? ImVec4(0.3f, 0.4f, 0.3f, 1.0f) : ImVec4(0.3f, 0.5f, 0.7f, 1.0f);
                    ImGui::ColorButton("thumb", thumb_color, ImGuiColorEditFlags_NoTooltip, ImVec2(70, 70));
                    ImGui::SameLine(140);

                    ImGui::BeginGroup();
                    ImGui::TextUnformatted(p.title.c_str());
                    ImGui::TextColored(ImVec4(0.6f, 0.6f, 0.6f, 1.0f), "u/%s - %s", p.author.c_str(), p.time_ago.c_str());
                    ImGui::TextColored(ImVec4(0.6f, 0.6f, 0.6f, 1.0f), "%s comments", p.comments_count.c_str());
                    ImGui::EndGroup();
                }
                ImGui::EndChild();
                ImGui::PopStyleColor(2);
                ImGui::PopStyleVar();
                ImGui::Spacing();
            }
        } else {
            if (ImGui::Button("<- Back")) selected_post_idx = -1;
            ImGui::Separator();
            if (selected_post_idx >= 0 && selected_post_idx < (int)display_posts.size()) {
                auto& p = display_posts[selected_post_idx];
                ImGui::SetWindowFontScale(1.3f);
                ImGui::TextWrapped("%s", p.title.c_str());
                ImGui::SetWindowFontScale(1.0f);
                ImGui::TextColored(ImVec4(0.8f, 0.8f, 0.8f, 1.0f), "u/%s - %s", p.author.c_str(), p.time_ago.c_str());
                ImGui::TextWrapped("%s", p.text.c_str());
                
                ImGui::Separator();
                ImGui::Text("Add a comment:");
                static char comment_buf[512] = "";
                ImGui::InputTextMultiline("##NewComment", comment_buf, IM_ARRAYSIZE(comment_buf), ImVec2(-1, 60));
                if (ImGui::Button("Reply")) {
                    std::string t = comment_buf; std::string target = p.hash; std::string b = local_current_branch;
                    if (!t.empty()) {
                        std::thread([t, target, b]() {
                            httplib::Client cli("http://127.0.0.1:8000");
                            std::string full_msg = t + "\n\nType: comment\nTarget: " + target + "\nValue: 0";
                            json j = {{"author", "EguiUser"}, {"message", full_msg}, {"branch", b}};
                            cli.Post("/api/commit", j.dump(), "application/json");
                        }).detach();
                        comment_buf[0] = '\0';
                    }
                }
                ImGui::SameLine();
                if (ImGui::Button(ICON_FA_CARET_UP " Upvote")) {
                    std::string target = p.hash; std::string b = local_current_branch;
                    std::thread([target, b]() {
                        httplib::Client cli("http://127.0.0.1:8000");
                        std::string full_msg = "Upvote\n\nType: vote\nTarget: " + target + "\nValue: 1";
                        json j = {{"author", "EguiUser"}, {"message", full_msg}, {"branch", b}};
                        cli.Post("/api/commit", j.dump(), "application/json");
                    }).detach();
                }
                ImGui::Separator();
                for (auto& c : p.comments) DrawComment(c, 0);
            }
        }
        ImGui::EndChild();
        ImGui::PopStyleColor();
        ImGui::End();

        ImGui::Render();
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        glfwSwapBuffers(window);
    }
    g_running = false;
    fetch_thread.join();
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
