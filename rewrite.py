import re

with open("gui_cpp/main.cpp", "r") as f:
    code = f.read()

# Find the start: "// 2-Column Layout Calculations"
start_idx = code.find("// 2-Column Layout Calculations")
# Find the end of the post details section: "ImGui::EndChild();\n        ImGui::PopStyleColor();\n\n        ImGui::End(); // MainLayout"
end_idx = code.find("ImGui::End(); // MainLayout", start_idx)

if start_idx != -1 and end_idx != -1:
    new_code = code[:start_idx] + """// 2-Column Layout Calculations
        float col1_width = 210.0f;
        float col2_width = ImGui::GetWindowWidth() - col1_width;

        // Fetch local posts (merge with mock for visual demo if empty)
        std::vector<Post> display_posts;
        {
            std::lock_guard<std::mutex> lock(g_posts_mutex);
            if (!g_posts.empty()) display_posts = g_posts;
            else display_posts = mock_posts; // fallback to mock for visuals
        }

        // Left Sidebar
        ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.10f, 0.10f, 0.10f, 1.0f));
        ImGui::BeginChild("Sidebar", ImVec2(col1_width, 0), false);
        ImGui::Spacing();
        if (ImGui::TreeNodeEx("Branches", ImGuiTreeNodeFlags_DefaultOpen)) {
            if (ImGui::TreeNodeEx("Popular", ImGuiTreeNodeFlags_DefaultOpen)) {
                ImGui::Text(" b/all");
                ImGui::Text(" b/popular");
                ImGui::TreePop();
            }
            if (ImGui::TreeNodeEx("Subscribed", ImGuiTreeNodeFlags_DefaultOpen)) {
                ImGui::Text(" b/news");
                
                ImGui::PushStyleColor(ImGuiCol_Header, ImVec4(0.2f, 0.35f, 0.35f, 1.0f));
                ImGui::Selectable(" b/gaming", true);
                ImGui::PopStyleColor();
                
                ImGui::Text(" b/technology");
                ImGui::Text(" b/aww");
                ImGui::Text(" b/programming");
                ImGui::TreePop();
            }
            ImGui::TreePop();
        }
        if (ImGui::TreeNodeEx("My Feed")) { ImGui::TreePop(); }
        if (ImGui::TreeNodeEx("Settings")) { ImGui::TreePop(); }
        ImGui::EndChild();
        ImGui::PopStyleColor();

        ImGui::SameLine(0, 0);

        // Main Center Column
        ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.12f, 0.12f, 0.12f, 1.0f));
        ImGui::BeginChild("CenterColumn", ImVec2(col2_width, 0), true);
        
        if (selected_post_idx == -1) {
            // Post Header in feed (like "b/all x")
            ImGui::BeginChild("FeedHeader", ImVec2(0, 30), false);
            ImGui::SetCursorPos(ImVec2(10, 5));
            ImGui::Button("b/all  " ICON_FA_XMARK);
            ImGui::EndChild();
            ImGui::Separator();
            ImGui::Spacing();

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
                if (!text.empty()) {
                    std::thread([text]() {
                        httplib::Client cli("http://127.0.0.1:8000");
                        json j = {{"author", "EguiUser"}, {"message", text}};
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
                
                // Highlight selected post
                if (i == selected_post_idx) {
                    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.4f, 0.4f, 0.4f, 1.0f));
                } else {
                    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.2f, 0.2f, 0.2f, 1.0f));
                }

                ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(10, 10));
                // Card background
                static std::map<size_t, bool> card_hovered;
                bool is_hovered = card_hovered[i];
                ImVec4 bg_color = is_hovered ? ImVec4(0.15f, 0.15f, 0.15f, 1.0f) : ImVec4(0.09f, 0.09f, 0.09f, 1.0f);
                ImGui::PushStyleColor(ImGuiCol_ChildBg, bg_color);
                
                if (ImGui::BeginChild(("Post" + std::to_string(i)).c_str(), ImVec2(0, 100), true)) {
                    card_hovered[i] = ImGui::IsWindowHovered();
                    
                    // Clickable area for selection
                    if (card_hovered[i] && ImGui::IsMouseClicked(0)) {
                        selected_post_idx = i;
                    }

                    // Left col: Votes
                    ImGui::BeginGroup();
                    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + 8);
                    ImGui::TextColored(ImVec4(0.5f, 0.5f, 0.5f, 1), ICON_FA_CARET_UP);
                    ImGui::Text("%s", p.score.c_str());
                    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + 8);
                    ImGui::TextColored(ImVec4(0.5f, 0.5f, 0.5f, 1), ICON_FA_CARET_DOWN);
                    ImGui::EndGroup();
                    
                    ImGui::SameLine(50);

                    // Middle col: Thumbnail placeholder
                    if (LoadTexture("../assets/thumb.png")) {
                        ImGui::Image((void*)(intptr_t)texture_cache["../assets/thumb.png"], ImVec2(70, 70));
                    } else {
                        ImVec4 thumb_color = (i%2 == 0) ? ImVec4(0.3f, 0.4f, 0.3f, 1.0f) : ImVec4(0.3f, 0.5f, 0.7f, 1.0f);
                        ImGui::ColorButton("thumb", thumb_color, ImGuiColorEditFlags_NoTooltip, ImVec2(70, 70));
                    }
                    
                    ImGui::SameLine(140);

                    // Right col: Text
                    ImGui::BeginGroup();
                    ImGui::PushTextWrapPos(ImGui::GetWindowWidth() - 10);
                    ImGui::TextUnformatted(p.title.c_str());
                    ImGui::PopTextWrapPos();
                    ImGui::Spacing();
                    ImGui::TextColored(ImVec4(0.6f, 0.6f, 0.6f, 1.0f), "b/%s: u/%s - %s", p.branch.c_str(), p.author.c_str(), p.time_ago.c_str());
                    ImGui::TextColored(ImVec4(0.6f, 0.6f, 0.6f, 1.0f), "%s comments", p.comments_count.c_str());
                    ImGui::EndGroup();
                }
                ImGui::EndChild();
                ImGui::PopStyleColor(); // Card Bg
                ImGui::PopStyleVar();   // Padding
                ImGui::PopStyleColor(); // Border
                ImGui::Spacing();
            }
        } else {
            // Post Details View
            if (ImGui::Button("<- Back to Feed")) {
                selected_post_idx = -1;
            }
            ImGui::Separator();
            ImGui::Spacing();

            if (selected_post_idx >= 0 && selected_post_idx < display_posts.size()) {
                auto& p = display_posts[selected_post_idx];
                ImGui::TextColored(ImVec4(0.8f, 0.8f, 0.8f, 1.0f), "b/%s", p.branch.c_str());
                ImGui::Spacing();
                
                ImGui::SetWindowFontScale(1.3f);
                ImGui::TextWrapped("%s", p.title.c_str());
                ImGui::SetWindowFontScale(1.0f);
                ImGui::Spacing();
                
                // Big image placeholder
                if (LoadTexture("../assets/thumb.png")) {
                    ImGui::Image((void*)(intptr_t)texture_cache["../assets/thumb.png"], ImVec2(col2_width - 40, 180));
                } else {
                    ImVec4 thumb_color = (selected_post_idx%2 == 0) ? ImVec4(0.3f, 0.4f, 0.3f, 1.0f) : ImVec4(0.3f, 0.5f, 0.7f, 1.0f);
                    ImGui::ColorButton("big_thumb", thumb_color, ImGuiColorEditFlags_NoTooltip, ImVec2(col2_width - 40, 180));
                }
                ImGui::Spacing();
                
                ImGui::TextColored(ImVec4(0.8f, 0.8f, 0.8f, 1.0f), "Author: u/%s - %s", p.author.c_str(), p.time_ago.c_str());
                ImGui::Spacing();
                ImGui::TextColored(ImVec4(0.6f, 0.6f, 0.6f, 1.0f), "Text:");
                ImGui::TextWrapped("%s", p.text.c_str());
                
                ImGui::Separator();
                ImGui::Spacing();
                
                for (auto& c : p.comments) {
                    DrawComment(c, 0);
                }
            }
        }
        ImGui::EndChild(); // CenterColumn
        ImGui::PopStyleColor();

        """ + code[end_idx:]

    with open("gui_cpp/main.cpp", "w") as f:
        f.write(new_code)
    print("Replaced layout successfully.")
else:
    print("Failed to find boundaries.", start_idx, end_idx)
