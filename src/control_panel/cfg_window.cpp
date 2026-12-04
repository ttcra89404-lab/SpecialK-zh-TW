// This is an open source non-commercial project. Dear PVS-Studio, please check it.
// PVS-Studio Static Code Analyzer for C, C++, C#, and Java: https://pvs-studio.com
/**
 * This file is part of Special K.
 *
 * Special K is free software : you can redistribute it
 * and/or modify it under the terms of the GNU General Public License
 * as published by The Free Software Foundation, either version 3 of
 * the License, or (at your option) any later version.
 *
 * Special K is distributed in the hope that it will be useful,
 *
 * But WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Special K.
 *
 *   If not, see <http://www.gnu.org/licenses/>.
 *
**/

#include <SpecialK/stdafx.h>

#include <SpecialK/control_panel/window.h>
#include <imgui/font_awesome.h>

bool
SK::ControlPanel::Window::Draw (void)
{
  const SK_RenderBackend& rb =
    SK_GetCurrentRenderBackend ();

  if ( ImGui::CollapsingHeader ("視窗管理###Window Management") )
  {
    ImGui::PushStyleColor (ImGuiCol_Header,        ImVec4 (0.02f, 0.68f, 0.90f, 0.45f));
    ImGui::PushStyleColor (ImGuiCol_HeaderHovered, ImVec4 (0.07f, 0.72f, 0.90f, 0.80f));
    ImGui::PushStyleColor (ImGuiCol_HeaderActive,  ImVec4 (0.14f, 0.78f, 0.87f, 0.80f));
    ImGui::TreePush       ("");

    if ((! rb.fullscreen_exclusive) && ImGui::CollapsingHeader ("樣式與位置###Style and Position", ImGuiTreeNodeFlags_DefaultOpen))
    {
      ImGui::TreePush ("");

      bool borderless        = config.window.borderless;
      bool center            = config.window.center;
      bool fullscreen        = config.window.fullscreen;

      // This is a nonsensical combination;
      //   borderless should always be set if fullscreen is...
      if (fullscreen && (! borderless))
        SK_GetCommandProcessor ()->ProcessCommandLine ("Window.Borderless true");

      if ( ImGui::Checkbox ( "無邊框  ###Borderless  ", &borderless ) )
      {
          //config.window.fullscreen = false;

        if (! config.window.fullscreen)
          SK_DeferCommand ("Window.Borderless toggle");
      }

      if (ImGui::IsItemHovered ())
      {
        if (! config.window.fullscreen)
        {
          ImGui::BeginTooltip ();
          if (borderless)
            ImGui::TextUnformatted ("加上 / 還原視窗邊框");
          else
            ImGui::TextUnformatted ("移除視窗邊框");
          ImGui::Separator  ();
          ImGui::BulletText ("遊戲必須設為一般視窗模式，這些覆寫設定才能正常運作。");
          ImGui::EndTooltip ();
        }

        else
          ImGui::SetTooltip ("勾選「全螢幕」時無法變更");
      }

      if (borderless)
      {
        ImGui::SameLine ();

        if ( ImGui::Checkbox ( "全螢幕無邊框###Fullscreen Borderless", &fullscreen ) )
        {
          config.window.fullscreen = fullscreen;
          SK_ImGui_AdjustCursor ();
        }

        if (ImGui::IsItemHovered ())
        {
          ImGui::BeginTooltip ();
          ImGui::Text         ("將無邊框視窗拉伸至填滿螢幕");
          //ImGui::Separator    ();
          //ImGui::BulletText   ("Framebuffer Resolution Unchanged (GPU-Side Upscaling)");
          //ImGui::BulletText   ("Upscaling to Match Desktop Resolution Adds AT LEAST 1 Frame of Input Latency!");
          ImGui::EndTooltip   ();
        }
      }

      if (! config.window.fullscreen)
      {
        ImGui::InputInt2 ("覆寫解析度", (int *)&config.window.res.override.x);

        if (ImGui::IsItemHovered ())
        {
          ImGui::BeginTooltip ();
          ImGui::Text         ("遊戲回報的視窗解析度不正確時使用");
          ImGui::Separator    ();
          ImGui::BulletText   ("0x0 = 停用");
          ImGui::BulletText   ("會在下次變更樣式 / 位置設定時套用");
          ImGui::EndTooltip   ();
        }
      }

      if (! (config.window.borderless && config.window.fullscreen))
      {
        if ( ImGui::Checkbox ( "置中###Center", &center ) ) {
          config.window.center = center;
          SK_ImGui_AdjustCursor ();
          //SK_DeferCommand ("Window.Center toggle");
        }

        if (ImGui::IsItemHovered ()) {
          ImGui::BeginTooltip ();
          ImGui::Text         ("讓渲染視窗永遠保持置中");
          ImGui::Separator    ();
          ImGui::BulletText   ( "啟用視窗置中時，無法使用拖曳鎖定 (Drag-Lock) 功能。"
                                "" );
          ImGui::EndTooltip   ();
        }

        ImGui::SameLine ();

        if (ImGui::Checkbox ("多螢幕模式###Multi-Monitor Mode", &config.window.multi_monitor_mode))
        {
          config.window.center = false;
          SK_ImGui_AdjustCursor ();
        }

        if (ImGui::IsItemHovered ()) {
          ImGui::BeginTooltip ();
          ImGui::Text         ("允許覆寫的解析度橫跨多個螢幕");
          ImGui::Separator    ();
          ImGui::BulletText   ("多螢幕模式下無法使用全螢幕與置中模式");
          ImGui::BulletText   ("可能會降低效能，請留意 Presentation Mode");
          ImGui::EndTooltip   ();
        }

        if (ImGui::TreeNode ("進階視窗位置###Advanced Window Position"))
        {
          if (! (config.window.center || config.window.multi_monitor_mode))
          {
            ImGui::TreePush    ("");
            ImGui::TextColored (ImVec4 (1.0f, 1.0f, 0.0f, 1.0f), "\n按 Ctrl + Shift + ScrollLock 切換拖曳鎖定 (Drag-Lock) 模式");
            ImGui::BulletText  ("適合用來調整無邊框視窗的位置。");
            ImGui::Text        ("");
            ImGui::TreePop     ();
          }

          bool pixel_perfect = ( config.window.offset.x.percent == 0.0 &&
                                 config.window.offset.y.percent == 0.0 );

          if (ImGui::Checkbox ("以像素對齊定位###Pixel-Aligned Placement", &pixel_perfect))
          {
            if (pixel_perfect) {
              config.window.offset.x.absolute = 0;
              config.window.offset.y.absolute = 0;
              config.window.offset.x.percent  = 0.0f;
              config.window.offset.y.percent  = 0.0f;
            }

            else {
              config.window.offset.x.percent  = 0.000001f;
              config.window.offset.y.percent  = 0.000001f;
              config.window.offset.x.absolute = 0;
              config.window.offset.y.absolute = 0;
            }
          }

          if (ImGui::IsItemHovered ())
            ImGui::SetTooltip ( "桌面解析度變更時，以像素對齊定位的行為可能不一致"
                                "");

          if (! config.window.center)
          {
            ImGui::SameLine ();

            ImGui::Checkbox   ("記住拖曳後的位置###Remember Dragged Position", &config.window.persistent_drag);

            if (ImGui::IsItemHovered ())
              ImGui::SetTooltip ( "記住用拖曳鎖定 (Drag-Lock) 移動的視窗位置，並在遊戲啟動時套用"
                                  "" );
          }

          bool moved = false;

          HMONITOR hMonitor =
            MonitorFromWindow ( rb.windows.device,
                                  /*config.display.monitor_default*/ MONITOR_DEFAULTTONEAREST );

          MONITORINFO mi  = { };
          mi.cbSize       = sizeof (mi);
          GetMonitorInfo (hMonitor, &mi);

          if (pixel_perfect)
          {
            int  x_pos        = std::abs (config.window.offset.x.absolute);
            int  y_pos        = std::abs (config.window.offset.y.absolute);

            bool right_align  = config.window.offset.x.absolute < 0;
            bool bottom_align = config.window.offset.y.absolute < 0;

            float extent_x    = sk::narrow_cast <float> (mi.rcMonitor.right  - mi.rcMonitor.left) / 2.0f + 1.0f;
            float extent_y    = sk::narrow_cast <float> (mi.rcMonitor.bottom - mi.rcMonitor.top)  / 2.0f + 1.0f;

            if (config.window.center) {
              extent_x /= 2.0f;
              extent_y /= 2.0;
            }

            // Do NOT Apply Immediately or the Window Will Oscillate While
            //   Adjusting the Slider
            static bool queue_move = false;

            float fx_pos =
              sk::narrow_cast <float> (x_pos),
                  fy_pos =
              sk::narrow_cast <float> (y_pos);

            moved  = ImGui::SliderFloat ("X 偏移###X Offset##WindowPix",       &fx_pos, 0.0f, extent_x, "%.0f 像素"); ImGui::SameLine ();
            moved |= ImGui::Checkbox    ("靠右對齊###Right-aligned##WindowPix",  &right_align);
            moved |= ImGui::SliderFloat ("Y 偏移###Y Offset##WindowPix",       &fy_pos, 0.0f, extent_y, "%.0f 像素"); ImGui::SameLine ();
            moved |= ImGui::Checkbox    ("靠下對齊###Bottom-aligned##WindowPix", &bottom_align);

            if (moved)
            {
              x_pos = sk::narrow_cast <int> (std::roundf (fx_pos));
              y_pos = sk::narrow_cast <int> (std::roundf (fy_pos));

              queue_move = true;
            }

            // We need to set pixel offset to 1 to do what the user expects
            //   these values to do... 0 = NO OFFSET, but the slider may move
            //     from right-to-left skipping 1.
            static bool reset_x_to_zero = false;
            static bool reset_y_to_zero = false;

            if (moved)
            {
              config.window.offset.x.absolute = x_pos * (right_align  ? -1 : 1);
              config.window.offset.y.absolute = y_pos * (bottom_align ? -1 : 1);

              if (right_align && config.window.offset.x.absolute >= 0)
                config.window.offset.x.absolute = -1;

              if (bottom_align && config.window.offset.y.absolute >= 0)
                config.window.offset.y.absolute = -1;

              if (config.window.offset.x.absolute == 0)
              {
                config.window.offset.x.absolute = 1;
                reset_x_to_zero = true;
              }

              if (config.window.offset.y.absolute == 0)
              {
                config.window.offset.y.absolute = 1;
                reset_y_to_zero = true;
              }
            }

            if (queue_move && (! ImGui::IsMouseDown (0)))
            {
              queue_move = false;

              SK_ImGui_AdjustCursor ();

              if (reset_x_to_zero) config.window.offset.x.absolute = 0;
              if (reset_y_to_zero) config.window.offset.y.absolute = 0;

              if (reset_x_to_zero || reset_y_to_zero)
                SK_ImGui_AdjustCursor ();

              reset_x_to_zero = false; reset_y_to_zero = false;
            }
          }

          else
          {
            float x_pos = std::abs (config.window.offset.x.percent);
            float y_pos = std::abs (config.window.offset.y.percent);

            x_pos *= 100.0f;
            y_pos *= 100.0f;

            bool right_align  = config.window.offset.x.percent < 0.0f;
            bool bottom_align = config.window.offset.y.percent < 0.0f;

            float extent_x = 50.05f;
            float extent_y = 50.05f;

            if (config.window.center) {
              extent_x /= 2.0f;
              extent_y /= 2.0f;
            }

            // Do NOT Apply Immediately or the Window Will Oscillate While
            //   Adjusting the Slider
            static bool queue_move = false;

            moved  = ImGui::SliderFloat ("X 偏移###X Offset##WindowRel",       &x_pos, 0.0f, extent_x, "%.3f %%"); ImGui::SameLine ();
            moved |= ImGui::Checkbox    ("靠右對齊###Right-aligned##WindowRel",  &right_align);
            moved |= ImGui::SliderFloat ("Y 偏移###Y Offset##WindowRel",       &y_pos, 0.0f, extent_y, "%.3f %%"); ImGui::SameLine ();
            moved |= ImGui::Checkbox    ("靠下對齊###Bottom-aligned##WindowRel", &bottom_align);

            // We need to set pixel offset to 1 to do what the user expects
            //   these values to do... 0 = NO OFFSET, but the slider may move
            //     from right-to-left skipping 1.
            static bool reset_x_to_zero = false;
            static bool reset_y_to_zero = false;

            if (moved)
            {
              queue_move = true;

              x_pos /= 100.0f;
              y_pos /= 100.0f;

              config.window.offset.x.percent = x_pos * (right_align  ? -1.0f : 1.0f);
              config.window.offset.y.percent = y_pos * (bottom_align ? -1.0f : 1.0f);

              if (right_align && config.window.offset.x.percent >= 0.0f)
                config.window.offset.x.percent = -0.01f;

              if (bottom_align && config.window.offset.y.percent >= 0.0f)
                config.window.offset.y.percent = -0.01f;

              if ( config.window.offset.x.percent <  0.000001f &&
                   config.window.offset.x.percent > -0.000001f )
              {
                config.window.offset.x.absolute = 1;
                reset_x_to_zero = true;
              }

              if ( config.window.offset.y.percent <  0.000001f &&
                   config.window.offset.y.percent > -0.000001f )
              {
                config.window.offset.y.absolute = 1;
                reset_y_to_zero = true;
              }
            }

            if (queue_move && (! ImGui::IsMouseDown (0)))
            {
              queue_move = false;

              SK_ImGui_AdjustCursor ();

              if (reset_x_to_zero) config.window.offset.x.absolute = 0;
              if (reset_y_to_zero) config.window.offset.y.absolute = 0;

              if (reset_x_to_zero || reset_y_to_zero)
                SK_ImGui_AdjustCursor ();

              reset_x_to_zero = false; reset_y_to_zero = false;
            }
          }

          ImGui::TreePop ();
        }
      }

      ImGui::SeparatorText ("視窗層級");
      ImGui::TreePush      ("");

      bool changed = false;

      changed |= ImGui::RadioButton ("不指定###No Preference",         &config.window.always_on_top,  NoPreferenceOnTop); ImGui::SameLine ();
      changed |= ImGui::RadioButton ("禁止最上層顯示###Prevent Always-On-Top", &config.window.always_on_top, PreventAlwaysOnTop); ImGui::SameLine ();
      changed |= ImGui::RadioButton ("強制最上層顯示###Force Always-On-Top",   &config.window.always_on_top,        AlwaysOnTop); ImGui::SameLine ();
      changed |= ImGui::RadioButton ("多工最上層顯示###Multitasking-On-Top",   &config.window.always_on_top,   SmartAlwaysOnTop);

      if (ImGui::IsItemHovered ())
      {
        ImGui::BeginTooltip ();
        ImGui::Text         ("自動提升或降低遊戲視窗層級，讓多工操作更順暢");
        ImGui::Separator    ();
        ImGui::BulletText   ("鍵盤滑鼠操作其他應用程式時，可改善影格節奏 (Frame Pacing)");
        ImGui::BulletText   ("在多螢幕視窗重疊的情況下也能啟用 G-Sync / FreeSync / VRR");
        ImGui::Separator    ();
        if (! config.window.background_render)
          ImGui::Text       (ICON_FA_INFO_CIRCLE " 搭配「繼續渲染」模式可達到更好的多工效果");
        if (! SK_IsInjected ())
          ImGui::Text       (ICON_FA_EXCLAMATION_TRIANGLE " 警告：使用本機注入 (Local Injection) 時，此功能可能無法穩定運作！");
        //ImGui::Text         (ICON_FA_EXCLAMATION_TRIANGLE " Advanced feature: Leave Global Injection running to raise windows dragged over the game");
        ImGui::EndTooltip   ();
      }

      if (changed)
      {
        auto always_on_top =
          config.window.always_on_top;

        if (always_on_top == NoPreferenceOnTop && rb.isFakeFullscreen ())
            always_on_top  = SmartAlwaysOnTop;

        switch (always_on_top)
        {
          case AlwaysOnTop:
          case SmartAlwaysOnTop: // Window is in foreground if user is interacting with it
            SK_DeferCommand ("Window.TopMost true");
            break;
          case PreventAlwaysOnTop:
            SK_DeferCommand ("Window.TopMost false");
            break;
          default:
            break;
        }
      }

      ImGui::TreePop ();
      ImGui::TreePop ();
    }

    if (ImGui::CollapsingHeader ("輸入 / 輸出行為###Input/Output Behavior", ImGuiTreeNodeFlags_DefaultOpen))
    {
      ImGui::TreePush ("");

      bool background_render = config.window.background_render;
      bool background_mute   = config.window.background_mute;

      ImGui::SeparatorText ("背景行為");
      ImGui::TreePush ("");

      if ( ImGui::Checkbox ( "遊戲靜音 ###Mute Game ", &background_mute ) )
        SK_DeferCommand    ("Window.BackgroundMute toggle");

      if (ImGui::IsItemHovered ())
        ImGui::SetTooltip ("其他視窗取得輸入焦點時將遊戲靜音");

      if (! rb.isTrueFullscreen ())
      {
        ImGui::SameLine ();

        const bool fake_fullscreen =
          config.render.dxgi.fake_fullscreen_mode;

        if (fake_fullscreen)
        {
          background_render = true;
          SK_ImGui_BeginDisabled ();
        }

        if ( ImGui::Checkbox ( "繼續渲染###Continue Rendering", &background_render ) )
          SK_DeferCommand    ("Window.BackgroundRender toggle");

        if (ImGui::IsItemHovered ())
        {
          ImGui::BeginTooltip ();
          ImGui::Text         ("阻擋傳給遊戲的應用程式切換通知");
          ImGui::Separator    ();
          ImGui::BulletText   ("大部分遊戲會繼續渲染");
          ImGui::BulletText   ("停用遊戲內建的 Alt+Tab 自動靜音功能");
          ImGui::BulletText   ("背景輸入行為請到「輸入管理 | 啟用 / 停用裝置」設定");
          if (fake_fullscreen)
          {
            ImGui::Separator  ();
            ImGui::Text       ("啟用「假全螢幕 (Fake Fullscreen)」時，此模式一律啟用");
          }
          ImGui::EndTooltip   ();
        }
        if (fake_fullscreen)
          SK_ImGui_EndDisabled();

        ImGui::SameLine    ();
        ImGui::SeparatorEx (ImGuiSeparatorFlags_Vertical);
        ImGui::SameLine    ();

        ImGui::Checkbox ("將前景視窗視為作用中###Treat Foreground as Active", &config.window.treat_fg_as_active);

        if (ImGui::IsItemHovered ())
        {
          ImGui::BeginTooltip ();
          ImGui::Text         ("讓遊戲把前景視窗視為作用中");
          ImGui::Separator    ();
          ImGui::BulletText   ("「繼續渲染」沒有如預期運作時可以試試");
          ImGui::BulletText   ("部分遊戲會檢查前景視窗來判斷自己是否為作用中");
          ImGui::BulletText   ("一般遊戲則是追蹤鍵盤焦點與啟用事件");
          ImGui::EndTooltip   ();
        }
      }

      ImGui::TreePop ();

      SK_ImGui_CursorBoundaryConfig (true);

      ImGui::SeparatorText ("螢幕保護程式行為");
      ImGui::TreePush ("");

      int screensaver_opt =
        config.window.disable_screensaver ? 2
                                          :
        config.window.fullscreen_no_saver ? 1
                                          : 0;

      bool behavior_changed =
       ImGui::Combo ( "###Screensaver_Behavior", &screensaver_opt,
        config.window.manage_screensaver ?
                        "Windows 預設\0"
                        "(無邊框) 全螢幕時停用\0"
                        "執行期間一律停用\0\0"
                                         :
                        "遊戲預設\0"
                        "(無邊框) 全螢幕時停用\0"
                        "執行期間一律停用\0\0", 3 );
  
      if (behavior_changed)
      {
        switch (screensaver_opt)
        {
          default:
          case 0:
            config.window.disable_screensaver = false;
            config.window.fullscreen_no_saver = false;
            break;
          case 1:
            config.window.disable_screensaver = false;
            config.window.fullscreen_no_saver = true;
            break;
          case 2:
            config.window.disable_screensaver = true;
            config.window.fullscreen_no_saver = true;
            break;
        }
      }

      ImGui::SameLine ();

      static bool orig_setting =                          config.window.manage_screensaver; 
      if (ImGui::Checkbox ("完全由 Special K 管理###Fully Managed By Special K", &config.window.manage_screensaver))
      {
        behavior_changed = true;
      }

      if (ImGui::IsItemHovered ())
      {
        ImGui::SetTooltip (
          "如果希望螢幕保護程式完全依照 Special K 的規則啟動，而不是交給遊戲管理，請使用此選項。"
          ""
        );
      }

      ImGui::SameLine ();
      if (ImGui::Checkbox ("偵測遊戲手把輸入###Handle Gamepad Input", &config.input.gamepad.blocks_screensaver))
      {
        behavior_changed = true;
      }

      if (ImGui::IsItemHovered ())
      {
        ImGui::SetTooltip (
          "除了 Windows 原本的鍵盤滑鼠閒置判斷外，也一併檢查遊戲手把是否閒置。"
          ""
        );
      }

      if (orig_setting != config.window.manage_screensaver)
      {
        ImGui::PushStyleColor (ImGuiCol_Text, ImColor::HSV (.3f, .8f, .9f).Value);
        ImGui::BulletText     ("可能需要重新啟動遊戲");
        ImGui::PopStyleColor  ();
      }

      if (behavior_changed)
        config.utility.save_async ();

      ImGui::TreePop ();
      ImGui::TreePop ();
    }

    ImGui::TreePop       ( );
    ImGui::PopStyleColor (3);

    return true;
  }

  return false;
}