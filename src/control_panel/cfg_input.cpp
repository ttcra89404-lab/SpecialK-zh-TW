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
#include <SpecialK/control_panel/input.h>
#include <SpecialK/render/d3d11/d3d11_core.h> // For HUDless keybinding

#include <imgui/font_awesome.h>

#include <hidclass.h>
#include <cwctype>

bool cursor_vis = false;

using namespace SK::ControlPanel;

extern std::vector <RAWINPUTDEVICE>
SK_RawInput_GetMice      (bool* pDifferent = nullptr);
extern std::vector <RAWINPUTDEVICE>
SK_RawInput_GetKeyboards (bool* pDifferent = nullptr);

extern int SK_ImGui_ProcessGamepadStatusBar (bool bDraw);

SK_LazyGlobal <SK::Framerate::Stats> gamepad_stats;
SK_LazyGlobal <SK::Framerate::Stats> gamepad_stats_filtered;

static auto constexpr _SampleCount = 1024;
struct FrameHistory {
  double   ms        [_SampleCount] = { };
  uint64_t timestamp [_SampleCount] = { };
  int      tail     = 0;
  double   last_avg = 0.0;
  double   avg      = 0.0;

  void insertSample (uint64_t qpcNow, double latency) noexcept
  {
    int        idx  = (tail++ % _SampleCount);
    ms        [idx] = latency;
    timestamp [idx] =  qpcNow;
  }

  double getAvg (uint64_t qpcNow) noexcept
  {
    double dAccum  = 0.0;
    double samples = 0.0;

    for (int idx = 0; idx < _SampleCount; ++idx)
    {
      if ( timestamp [idx] != 0                        &&
                  ms [idx] >  0.01f                    &&
           timestamp [idx] >= qpcNow - SK_QpcFreq * 30 &&
           timestamp [idx] != qpcNow )
      {
        dAccum += ms [idx];
        samples++;
      }
    }

    avg =
      samples > 0 ?
          (dAccum / samples)
                  : 0.0;

    return avg;
  }
};

void SK_ImGui_UpdateCursor (void)
{
  extern
  POINT                          SK_ImGui_LastKnownCursorPos;
  POINT               orig_pos = SK_ImGui_LastKnownCursorPos;
  //SK_GetCursorPos (&orig_pos);

  SK_SetCursorPos (game_window.actual.window.left + (game_window.actual.window.right  - game_window.actual.window.left) / 2,
                   game_window.actual.window.top  + (game_window.actual.window.bottom - game_window.actual.window.top)  / 2);

  SK_ImGui_Cursor.update ();

  SK_SetCursorPos (orig_pos.x, orig_pos.y);
}

extern ImVec2& __SK_ImGui_LastWindowCenter (void);
#define SK_ImGui_LastWindowCenter  __SK_ImGui_LastWindowCenter()

void
SK_ImGui_CenterCursorAtPos (ImVec2& center = SK_ImGui_LastWindowCenter)
{
  auto& io =
    ImGui::GetIO ();

  // Ignore this if the cursor is in a different application
  POINT                 ptCursor;
  if (SK_GetCursorPos (&ptCursor))
  {
    GetWindowRect (game_window.hWnd,
                  &game_window.actual.window);
    if (PtInRect (&game_window.actual.window, ptCursor))
    {
      if (center.x == -1.0f && center.y == -1.0f)
      {
        center.x = io.DisplaySize.x / 2;
        center.y = io.DisplaySize.y / 2;
      }

      SK_ImGui_Cursor.pos.x = static_cast <LONG> (center.x);
      SK_ImGui_Cursor.pos.y = static_cast <LONG> (center.y);

      io.MousePos.x = center.x;
      io.MousePos.y = center.y;

      POINT screen_pos = SK_ImGui_Cursor.pos;

      SK_ImGui_Cursor.LocalToScreen (&screen_pos);
      SK_SetCursorPos               ( screen_pos.x,
                                      screen_pos.y );
    }
  }
}

void
SK_ImGui_CenterCursorOnWindow (void)
{
  return
    SK_ImGui_CenterCursorAtPos ();
}

static const auto Keybinding =
[] (SK_ConfigSerializedKeybind* binding, sk::ParameterStringW* param) ->
auto
{
  if (! (binding != nullptr && param != nullptr))
    return false;

  std::string label =
    SK_WideCharToUTF8 (binding->human_readable);

  ImGui::PushID (binding->bind_name);

  if (SK_ImGui_KeybindSelect (binding, label.c_str ()))
  {
    ImGui::OpenPopup (        binding->bind_name);
                              binding->assigning = true;
  }

  std::wstring original_binding = binding->human_readable;

  SK_ImGui_KeybindDialog (binding);

  ImGui::PopID ();

  if (original_binding != binding->human_readable)
  {
    param->store (binding->human_readable);

    return true;
  }

  return false;
};

static DWORD last_xinput     = 0;
static DWORD last_scepad     = 0;
static DWORD last_wgi        = 0;
static DWORD last_hid        = 0;
static DWORD last_di7        = 0;
static DWORD last_di8        = 0;
static DWORD last_steam      = 0;
static DWORD last_messagebus = 0;
static DWORD last_rawinput   = 0;
static DWORD last_gameinput  = 0;
static DWORD last_winhook    = 0;
static DWORD last_winmm      = 0;
static DWORD last_win32      = 0;

static DWORD hide_xinput     = 0;
static DWORD hide_scepad     = 0;
static DWORD hide_wgi        = 0;
static DWORD hide_hid        = 0;
static DWORD hide_di7        = 0;
static DWORD hide_di8        = 0;
static DWORD hide_steam      = 0;
static DWORD hide_messagebus = 0;
static DWORD hide_rawinput   = 0;
static DWORD hide_gameinput  = 0;
static DWORD hide_winhook    = 0;
static DWORD hide_winmm      = 0;
static DWORD hide_win32      = 0;

bool
SK::ControlPanel::Input::Draw (void)
{
  bool bHasPlayStation  = (last_scepad != 0);
  bool bHasSimpleBluetooth = false;
  bool bHasBluetooth       = false;
  bool bHasNonBluetooth    = false;
  bool bHasDualSense       = false;
  bool bHasDualSenseEdge   = false;
  bool bHasDualShock4      = false;
  bool bHasDualShock4v2    = false;
  bool bHasDualShock4v2_Bt = false;

  for ( auto& ps_controller : SK_HID_PlayStationControllers )
  {
    if (ps_controller.bConnected)
    {
      if ( ps_controller.bDualSense ||
           ps_controller.bDualSenseEdge )
      {
        bHasDualSense = true;

        if (ps_controller.bDualSenseEdge)
          bHasDualSenseEdge = true;
      }

      if (ps_controller.bDualShock4)
      {
        if (ps_controller.pid == SK_HID_PID_DUALSHOCK4_REV2)
          bHasDualShock4v2 = true;
        else
          bHasDualShock4 = true;
      }

      if (ps_controller.bBluetooth)
      {
        if (ps_controller.pid == SK_HID_PID_DUALSHOCK4_REV2 &&
            ps_controller.bSimpleMode)
        {
          bHasDualShock4v2_Bt = true;
        }

        bHasSimpleBluetooth = ps_controller.bSimpleMode;
        bHasBluetooth       = true;
      }
      else
        bHasNonBluetooth = true;

      bHasPlayStation = true;
    }
  }

  if (bHasPlayStation)
    ImGui::SetNextItemOpen (true, ImGuiCond_Once);

  const bool input_mgmt_open =
    ImGui::CollapsingHeader ("輸入管理###Input Management");

  if (config.imgui.show_input_apis)
  {
    auto perfNow =
      static_cast <uint64_t> (SK_QueryPerf ().QuadPart);

    struct { ULONG reads  [XUSER_MAX_COUNT]; } xinput     { };
    struct { ULONG reads;                    } sce_pad    { };
    struct { ULONG reads;                    } wgi        { };
    struct { ULONG reads  [XUSER_MAX_COUNT];
             BOOL  active [XUSER_MAX_COUNT]; } steam      { };
    struct { ULONG reads;                    } winmm      { };
    struct { ULONG reads;                    } messagebus { };

    struct { ULONG kbd_reads, mouse_reads;   } winhook    { };

    struct { ULONG kbd_reads, mouse_reads, gamepad_reads; } di7        { };
    struct { ULONG kbd_reads, mouse_reads, gamepad_reads; } di8        { };
    struct { ULONG kbd_reads, mouse_reads, gamepad_reads; } hid        { };
    struct { ULONG kbd_reads, mouse_reads, gamepad_reads; } raw_input  { };
    struct { ULONG kbd_reads, mouse_reads, gamepad_reads; } game_input { };

    struct { ULONG cursorpos,      keystate,
               keyboardstate, asynckeystate;              } win32      { };

    static auto& xinput_reads  = SK_XInput_Backend->reads;
    static auto& steam_reads   = SK_Steam_Backend->reads;
    static auto& steam_views   = SK_Steam_Backend->viewed;
    static auto& sce_reads     = SK_ScePad_Backend->reads     [2/*sk_input_dev_type::Gamepad*/];
    static auto& wgi_reads     = SK_WGI_Backend->reads        [2/*sk_input_dev_type::Gamepad*/];
    static auto& winmm_reads   = SK_WinMM_Backend->reads      [2];
    static auto& mbus_reads    = SK_MessageBus_Backend->reads [2];
    static auto& winhook_reads = SK_WinHook_Backend->reads;
    static auto& di7_reads     = SK_DI7_Backend->reads;
    static auto& di8_reads     = SK_DI8_Backend->reads;
    static auto& hid_reads     = SK_HID_Backend->reads;
    static auto& raw_reads     = SK_RawInput_Backend->reads;
    static auto& ginput_reads  = SK_GameInput_Backend->reads;
    static auto& win32_reads   = SK_Win32_Backend->reads;

    xinput.reads [0]        = xinput_reads  [0];
    xinput.reads [1]        = xinput_reads  [1];
    xinput.reads [2]        = xinput_reads  [2];
    xinput.reads [3]        = xinput_reads  [3];

    steam.reads  [0]        = steam_reads   [0];
    steam.active [0]        = 
      ReadULong64Acquire (&steam_views.gamepad_xbox       ) > (perfNow - SK_PerfFreq / 2);
    steam.reads  [1]        = steam_reads   [1];
    steam.active [1]        =
      ReadULong64Acquire (&steam_views.gamepad_playstation) > (perfNow - SK_PerfFreq / 2);
    steam.reads  [2]        = steam_reads   [2];
    steam.active [2]        =
      ReadULong64Acquire (&steam_views.gamepad_generic    ) > (perfNow - SK_PerfFreq / 2);
    steam.reads  [3]        = steam_reads   [3];
    steam.active [3]        =
      ReadULong64Acquire (&steam_views.gamepad_nintendo   ) > (perfNow - SK_PerfFreq / 2);

    sce_pad.reads           = sce_reads;
    wgi.reads               = wgi_reads;
    winmm.reads             = winmm_reads;
    messagebus.reads        = mbus_reads;

    winhook.kbd_reads       = winhook_reads [1];
    winhook.mouse_reads     = winhook_reads [0];

    di7.kbd_reads           = di7_reads     [1];
    di7.mouse_reads         = di7_reads     [0];
    di7.gamepad_reads       = di7_reads     [2];

    di8.kbd_reads           = di8_reads     [1];
    di8.mouse_reads         = di8_reads     [0];
    di8.gamepad_reads       = di8_reads     [2];

    hid.kbd_reads           = hid_reads     [1];
    hid.mouse_reads         = hid_reads     [0];
    hid.gamepad_reads       = hid_reads     [2];

    raw_input.kbd_reads     = raw_reads     [1];
    raw_input.mouse_reads   = raw_reads     [0];
    raw_input.gamepad_reads = raw_reads     [2];

    game_input.kbd_reads    = ginput_reads  [1];
    game_input.mouse_reads  = ginput_reads  [0];
    game_input.gamepad_reads= ginput_reads  [2];

    win32.asynckeystate     = win32_reads   [3];
    win32.keyboardstate     = win32_reads   [2];
    win32.keystate          = win32_reads   [1];
    win32.cursorpos         = win32_reads   [0];


    // Implictly hide slots before tallying read/write activity, these slots
    //   read-back neutral data and are effectively hidden
    if (config.input.gamepad.xinput.disable [0]) SK_XInput_Backend->last_frame.hidden [0] = 1;
    if (config.input.gamepad.xinput.disable [1]) SK_XInput_Backend->last_frame.hidden [1] = 1;
    if (config.input.gamepad.xinput.disable [2]) SK_XInput_Backend->last_frame.hidden [2] = 1;
    if (config.input.gamepad.xinput.disable [3]) SK_XInput_Backend->last_frame.hidden [3] = 1;


#define UPDATE_BACKEND_TIMES(backend,name,func)                                         \
  if ((SK_##backend##_Backend)->##func ())                                              \
  {                                                                                     \
    last_##name = SK_##backend##_Backend->active.hidden ? last_##name   : current_time; \
    hide_##name = SK_##backend##_Backend->active.hidden ? current_time  : hide_##name;  \
  }

    UPDATE_BACKEND_TIMES (XInput,         xinput, nextFrame);
    UPDATE_BACKEND_TIMES (ScePad,         scepad, nextFrame);
    UPDATE_BACKEND_TIMES (WGI,               wgi, nextFrame);
    UPDATE_BACKEND_TIMES (MessageBus, messagebus, nextFrame);
    UPDATE_BACKEND_TIMES (Steam,           steam, nextFrame);
    UPDATE_BACKEND_TIMES (HID,               hid, nextFrame);
    UPDATE_BACKEND_TIMES (DI7,               di7, nextFrame);
    UPDATE_BACKEND_TIMES (DI8,               di8, nextFrame);
    UPDATE_BACKEND_TIMES (RawInput,     rawinput, nextFrame);
    UPDATE_BACKEND_TIMES (GameInput,   gameinput, nextFrame);
    UPDATE_BACKEND_TIMES (WinHook,       winhook, nextFrame);
    UPDATE_BACKEND_TIMES (Win32,           win32, nextFrameWin32);
    UPDATE_BACKEND_TIMES (WinMM,           winmm, nextFrame);

#define SETUP_LABEL_COLOR(name,threshold)                           \
      const DWORD input_time = std::max (last_##name, hide_##name); \
                                                                    \
      ImGui::PushStyleColor (ImGuiCol_Text, ImColor::HSV (0.4f - (0.4f * ((float)current_time - \
                                                                          (float)  input_time) / (threshold)), (hide_##name >= last_##name) ? 0.0f : 1.0f, \
                                                                                                               (hide_##name >= last_##name) ? 0.6f : 0.8f).Value);

    if ( last_steam > current_time - 500UL ||
         hide_steam > current_time - 500UL )
    {
      if (SK::SteamAPI::AppID () > 0)
      {
        SETUP_LABEL_COLOR (steam, 500.0f);

        ImGui::SameLine ( );
        ImGui::Text ("       Steam");
        ImGui::PopStyleColor ( );

        //bool is_emulating_xinput =
        //  steam_ctx.Input ()->GetControllerForGamepadIndex (0) != 0;

        if (ImGui::BeginItemTooltip ())
        {
          ImGui::BeginGroup  ( );
            if (steam.active [0]) ImGui::TextUnformatted ("Xbox");
            if (steam.active [1]) ImGui::TextUnformatted ("PlayStation");
            if (steam.active [2]) ImGui::TextUnformatted ("Generic");
            if (steam.active [3]) ImGui::TextUnformatted ("Nintendo");
          ImGui::EndGroup    ( );
          ImGui::SameLine    ( );
          ImGui::BeginGroup  ( );
            if (steam.active [0]) ImGui::Text ("%lu", steam.reads [0]);
            if (steam.active [1]) ImGui::Text ("%lu", steam.reads [1]);
            if (steam.active [2]) ImGui::Text ("%lu", steam.reads [2]);
            if (steam.active [3]) ImGui::Text ("%lu", steam.reads [3]);
          ImGui::EndGroup    ( );
          ImGui::EndTooltip  ( );
        }

        //if (is_emulating_xinput && ImGui::IsItemClicked ())
        //{
        //  steam_ctx.Input ()->ShowBindingPanel (
        //    steam_ctx.Input ()->GetControllerForGamepadIndex (0)
        //  );
        //}
      }
    }

    if ( last_xinput > current_time - 500UL ||
         hide_xinput > current_time - 500UL )
    {
      SETUP_LABEL_COLOR (xinput, 500.0f);

      ImGui::SameLine       ();
      ImGui::Text           ("       %s", SK_XInput_GetPrimaryHookName ());
      ImGui::PopStyleColor  ();

      if (ImGui::BeginItemTooltip ())
      {
        ImGui::BeginGroup ();
        for ( int i = 0 ; i < XUSER_MAX_COUNT ; ++i )
        {
          if (xinput.reads [i] > 0)
            ImGui::Text     ("Gamepad %d     %lu", i, xinput.reads [i]);
        }
        ImGui::EndGroup   ();
        ImGui::SameLine   ();
        ImGui::BeginGroup ();
        for ( int i = 0 ; i < XUSER_MAX_COUNT ; ++i )
        {
          if (xinput.reads [i] > 0)
          {
            ImGui::TextColored ( ImVec4 (1.f, 0.f, 0.f, 1.f),
              config.input.gamepad.xinput.disable [i] ?
                                      "  Disabled" : "" );
          }
        }
        ImGui::EndGroup   ();
        ImGui::EndTooltip ();
      }
    }

    if ( last_wgi > current_time - 500UL ||
         hide_wgi > current_time - 500UL )
    {
      if (SK_HID_PlayStationControllers.empty ())
        SK_WGI_EmulatedPlayStation = false;

      else
      {
        bool bConnected = false;

        for (auto& controller : SK_HID_PlayStationControllers)
        {
          if (controller.bConnected)
          {
            bConnected = true;
            break;
          }
        }

        if (! bConnected)
          SK_WGI_EmulatedPlayStation = false;
      }

      SETUP_LABEL_COLOR (wgi, 500.0f);

      ImGui::SameLine      ();
      ImGui::Text          (SK_WGI_EmulatedPlayStation ? "    Windows.Gaming.Input  " ICON_FA_PLAYSTATION
                                                       : "      Windows.Gaming.Input");
      ImGui::PopStyleColor ();

      if (ImGui::BeginItemTooltip ())
      {
        ImGui::Text       ("Gamepad     %lu", wgi.reads);
        ImGui::EndTooltip ();
      }
    }

    if ( last_scepad > current_time - 500UL ||
         hide_scepad > current_time - 500UL )
    {
      SETUP_LABEL_COLOR (scepad, 500.0f);

      ImGui::SameLine       ();
      ImGui::Text           ("       PlayStation");
      ImGui::PopStyleColor  ();
    }

    if ( last_hid > current_time - 500UL ||
         hide_hid > current_time - 500UL )
    {
      SETUP_LABEL_COLOR (hid, 500.0f);

      ImGui::SameLine       ();
      ImGui::Text           ("       HID");
      ImGui::PopStyleColor  ();

      if (ImGui::BeginItemTooltip ())
      {
        if (hid.kbd_reads > 0)
          ImGui::Text       ("Keyboard    %lu", hid.kbd_reads);
        if (hid.mouse_reads > 0)
          ImGui::Text       ("Mouse       %lu", hid.mouse_reads);
        if (hid.gamepad_reads > 0)
          ImGui::Text       ("Gamepad     %lu", hid.gamepad_reads);

        ImGui::EndTooltip   ();
      }
    }

    if ( last_winmm > current_time - 500UL ||
         hide_winmm > current_time - 500UL )
    {
      SETUP_LABEL_COLOR (winmm, 500.0f);

      ImGui::SameLine      ();
      ImGui::Text          ("    WinMM Joystick");
      ImGui::PopStyleColor ();

      if (ImGui::BeginItemTooltip ())
      {
        if (winmm.reads > 0)
          ImGui::Text     ("Gamepad     %lu", winmm.reads);
        ImGui::EndTooltip ();
      }
    }

    // MessageBus is technically third-party software polling input from within
    //  the game's process... reporting its activity is not useful to end-users
#if 0
    if (last_messagebus > current_time - 500UL || hide_messagebus > current_time - 500UL)
    {
      SETUP_LABEL_COLOR (messagebus, 500.0f);

      ImGui::SameLine       ();
      ImGui::Text           ("       NVIDIA MessageBus");
      ImGui::PopStyleColor  ();

      if (ImGui::BeginItemTooltip ())
      {
        if (messagebus.reads > 0)
          ImGui::Text     ("Gamepad     %lu", messagebus.reads);
        ImGui::EndTooltip ();
      }
    }
#endif

    if ( last_di7 > current_time - 500UL ||
         hide_di7 > current_time - 500UL )
    {
      SETUP_LABEL_COLOR (di7, 500.0f);

      ImGui::SameLine      ();
      ImGui::Text          ("       DirectInput 7");
      ImGui::PopStyleColor ();

      if (ImGui::BeginItemTooltip ())
      {
        if (di7.kbd_reads > 0) {
          ImGui::Text      ("Keyboard  %lu", di7.kbd_reads);
        }
        if (di7.mouse_reads > 0) {
          ImGui::Text      ("Mouse     %lu", di7.mouse_reads);
        }
        if (di7.gamepad_reads > 0) {
          ImGui::Text      ("Gamepad   %lu", di7.gamepad_reads);
        };

        ImGui::EndTooltip  ();
      }
    }

    if ( last_di8 > current_time - 500UL ||
         hide_di8 > current_time - 500UL )
    {
      SETUP_LABEL_COLOR (di8, 500.0f);

      ImGui::SameLine      ();
      ImGui::Text          ("       DirectInput 8");
      ImGui::PopStyleColor ();

      if (ImGui::BeginItemTooltip ())
      {
        if (di8.kbd_reads > 0) {
          ImGui::Text      ("Keyboard  %lu", di8.kbd_reads);
        }
        if (di8.mouse_reads > 0) {
          ImGui::Text      ("Mouse     %lu", di8.mouse_reads);
        }
        if (di8.gamepad_reads > 0) {
          ImGui::Text      ("Gamepad   %lu", di8.gamepad_reads);
        };

        ImGui::EndTooltip  ();
      }
    }

    if ( last_gameinput > current_time - 500UL ||
         hide_gameinput > current_time - 500UL )
    {
      SETUP_LABEL_COLOR (gameinput, 500.0f);

      ImGui::SameLine      ();
      ImGui::Text          (SK_GameInput_EmulatedPlayStation ?
                  "         GameInput  " ICON_FA_PLAYSTATION :
                  "         GameInput");
      ImGui::PopStyleColor ();

      if (ImGui::BeginItemTooltip ())
      {
        if (game_input.kbd_reads > 0) {
          ImGui::Text      ("Keyboard   %lu", game_input.kbd_reads);
        }
        if (game_input.mouse_reads > 0) {
          ImGui::Text      ("Mouse      %lu", game_input.mouse_reads);
        }
        if (game_input.gamepad_reads > 0) {
          ImGui::Text      ("Gamepad    %lu", game_input.gamepad_reads);
        }

        ImGui::EndTooltip  ();
      }
    }

    if ( last_winhook > current_time - 10000UL ||
         hide_winhook > current_time - 10000UL )
    {
      SETUP_LABEL_COLOR (winhook, 10000.0f);

      ImGui::SameLine      ();
      ImGui::Text ("       Windows Hook");
      ImGui::PopStyleColor ();

      if (ImGui::BeginItemTooltip ())
      {
        if (winhook.mouse_reads > 0)
          ImGui::Text      ("Mouse      %lu", winhook.mouse_reads);
        if (winhook.kbd_reads > 0)
          ImGui::Text      ("Keyboard   %lu", winhook.kbd_reads);
        ImGui::EndTooltip  ();
      }
    }

    if ( last_win32 > current_time - 10000UL ||
         hide_win32 > current_time - 10000UL )
    {
      SETUP_LABEL_COLOR (win32, 10000.0f);

      ImGui::SameLine      ();
      ImGui::Text ("       Win32");
      ImGui::PopStyleColor ();

      if (ImGui::BeginItemTooltip ())
      {
        ImGui::BeginGroup  ();
        if (win32.asynckeystate > 0)
          ImGui::TextUnformatted
                           ("GetAsyncKeyState\t");
        if (win32.keystate > 0)
          ImGui::TextUnformatted
                           ("GetKeyState\t");
        if (win32.keyboardstate > 0)
          ImGui::TextUnformatted
                           ("GetKeyboardState\t");
        if (win32.cursorpos > 0)
          ImGui::TextUnformatted
                           ("GetCursorPos\t");

        ImGui::EndGroup    ();
        ImGui::SameLine    ();
        ImGui::BeginGroup  ();

        if (win32.asynckeystate > 0)
          ImGui::Text      ("%lu", win32.asynckeystate);
        if (win32.keystate > 0)
          ImGui::Text      ("%lu", win32.keystate);
        if (win32.keyboardstate > 0)
          ImGui::Text      ("%lu", win32.keyboardstate);
        if (win32.cursorpos > 0)
          ImGui::Text ("%lu", win32.cursorpos);
        ImGui::EndGroup    ();
        ImGui::EndTooltip  ();
      }
    }

    // Place Raw Input at the end, since it's the most likely to disappear
    if ( last_rawinput > current_time - 500UL ||
         hide_rawinput > current_time - 500UL )
    {
      SETUP_LABEL_COLOR (rawinput, 500.0f);

      ImGui::SameLine      ();
      ImGui::Text          ("       Raw Input");
      ImGui::PopStyleColor ();

      if (ImGui::BeginItemTooltip ())
      {
        if (raw_input.kbd_reads > 0) {
          ImGui::Text      ("Keyboard   %lu", raw_input.kbd_reads);
        }
        if (raw_input.mouse_reads > 0) {
          ImGui::Text      ("Mouse      %lu", raw_input.mouse_reads);
        }
        if (raw_input.gamepad_reads > 0) {
          ImGui::Text      ("Gamepad    %lu", raw_input.gamepad_reads);
        }

        ImGui::EndTooltip  ();
      }
    }
  }

  if (input_mgmt_open)
  {
    ImGui::PushStyleColor (ImGuiCol_Header,        ImVec4 (0.90f, 0.68f, 0.02f, 0.45f));
    ImGui::PushStyleColor (ImGuiCol_HeaderHovered, ImVec4 (0.90f, 0.72f, 0.07f, 0.80f));
    ImGui::PushStyleColor (ImGuiCol_HeaderActive,  ImVec4 (0.87f, 0.78f, 0.14f, 0.80f));
    ImGui::TreePush       ("");

    if (ImGui::CollapsingHeader ("滑鼠###Mouse"))
    {
      auto _CursorBoundaryWidget = [&]()
      {
        ImGui::BeginGroup             ();
        ImGui::SeparatorEx            (ImGuiSeparatorFlags_Vertical);
        ImGui::SameLine               ();
        SK_ImGui_CursorBoundaryConfig (false);
        ImGui::EndGroup               ();
      };

      ImGui::TreePush ("");
      ImGui::BeginGroup ();
      ImGui::BeginGroup ();

      const bool        allow_show_cursor =
        config.input.ui.allow_show_cursor,
                     cursor_manage =
        config.input.cursor.manage;

      if (! allow_show_cursor)
      SK_ImGui_BeginDisabled ();
      bool bIdleHideChange =
      ImGui::Checkbox ( "自動隱藏滑鼠游標###Auto Hide Mouse Cursor", &config.input.cursor.manage );
      if (! allow_show_cursor)
      SK_ImGui_EndDisabled ();

      auto button_size =
        ImGui::GetItemRectSize ();

      if ( bIdleHideChange )
        SK_ImGui_Cursor.force = sk_cursor_state::None;

      ImVec2 vCursorWidgetPos (0.0f, 0.0f);

      float seconds =
        (float)config.input.cursor.timeout  / 1000.0f;

      const float val =
        config.input.cursor.manage ? 1.0f : 0.0f;

      ImGui::PushStyleColor (ImGuiCol_FrameBg,        ImVec4 ( 0.3f,  0.3f,  0.3f,  val));
      ImGui::PushStyleColor (ImGuiCol_FrameBgHovered, ImVec4 ( 0.6f,  0.6f,  0.6f,  val));
      ImGui::PushStyleColor (ImGuiCol_FrameBgActive,  ImVec4 ( 0.9f,  0.9f,  0.9f,  val));
      ImGui::PushStyleColor (ImGuiCol_SliderGrab,     ImVec4 ( 1.0f,  1.0f,  1.0f, 1.0f));

      bool disable_cursor_autohide_ui = false;
      if (!cursor_manage || !allow_show_cursor)
      {
        disable_cursor_autohide_ui = true;
        SK_ImGui_BeginDisabled ();
      }
      ImGui::PushItemWidth (button_size.x);
      if ( ImGui::SliderFloat ("###SecondsBeforeHidingCursor",
                                 &seconds, 0.0f, 10.0f, seconds > 0.0 ? "閒置 %.2f 秒" : "一律隱藏" ) )
      {
        config.input.cursor.timeout =
          static_cast <LONG> ( seconds * 1000.0f );
      }
      ImGui::PopItemWidth( );
      ImGui::PopStyleColor(4);

      ImGui::TreePush   ("");
      ImGui::Checkbox   ( "手把操作時隱藏###Gamepad Deactivates",
                                    &config.input.cursor.gamepad_deactivates );
      ImGui::SetItemTooltip
                        (
        "偵測到 XInput (Xbox) 或 HID (PlayStation) 手把輸入時，自動隱藏游標。"
                           );
      if (disable_cursor_autohide_ui)
      SK_ImGui_EndDisabled();
      ImGui::SameLine   (  );
      ImGui::TreePop    (  );
      ImGui::EndGroup   (  );
      ImGui::SameLine   (  );
      ImGui::SeparatorEx(ImGuiSeparatorFlags_Vertical);
      ImGui::EndGroup   (  );
      ImGui::SameLine   (  );
      _CursorBoundaryWidget
                        (  );

#if 0
      ImGui::BeginGroup    (  );
      ImGui::Text          ("滑鼠有問題？");
      ImGui::TreePush      ("");

      ImGui::Checkbox      ("修正 Synaptics 捲動###Fix Synaptics Scroll", &config.input.mouse.fix_synaptics);

      if (ImGui::BeginItemTooltip ())
      {
        ImGui::Text        ("為觸控板捲動補上缺少的 DirectInput / RawInput / HID 事件");
        ImGui::Separator   ();
        ImGui::BulletText  ("Synaptics 觸控板只會產生 Win32 API 訊息，大部分遊戲偵測不到捲動事件。");
        ImGui::BulletText  ("啟用後會嘗試為 Synaptics 驅動程式補上缺少的輸入 API。");
        ImGui::EndTooltip  ();
      }

      ImGui::TreePop       ();
      ImGui::EndGroup      ();

      ImGui::SameLine      ();
      ImGui::SeparatorEx   (ImGuiSeparatorFlags_Vertical);
      ImGui::SameLine      ();
#endif

      ImGui::SeparatorText ("滑鼠輸入攔截");
      ImGui::BeginGroup    (  );
      ImGui::TreePush      ("");
      if (ImGui::Checkbox  ("顯示介面時阻擋滑鼠輸入###Block Mouse Input when Overlay is Visible", &config.input.ui.capture_mouse))
      {
        SK_ImGui_UpdateCursor ();
        //SK_ImGui_AdjustCursor ();
      }

      if (ImGui::BeginItemTooltip ())
      {
        ImGui::TextColored (ImVec4 (1.f, 1.f, 1.f, 1.f),
                            "顯示此介面時，讓遊戲偵測不到任何形式的滑鼠輸入。");
        ImGui::EndTooltip  ();
      }

      if (! config.input.ui.capture_mouse)
      {
        ImGui::SameLine (0.0f, 15);
        ImGui::Checkbox ("沒有顯示游標時阻擋滑鼠輸入###Block Mouse Input if No Cursor is Visible", &config.input.ui.capture_hidden);

        if (ImGui::BeginItemTooltip ())
        {
          ImGui::BulletText ("一般情況下，只要游標不在 SK 介面上，SK 會讓遊戲收到滑鼠點擊與移動。");
          ImGui::BulletText ("系統游標沒有顯示時，遊戲通常處於滑鼠視角模式 (mouselook)... 可能會造成介面操作問題。");
          ImGui::EndTooltip ();
        }
      }

      ImGui::TreePop  ();
      ImGui::EndGroup ();
      ImGui::TreePop  ();
    }

    bool bKeyboard =
      ImGui::CollapsingHeader ("鍵盤###Keyboard");

    if (bKeyboard)
    {
      ImGui::TreePush ("");

      static std::set <SK_ConfigSerializedKeybind *>
        keybinds = {
          &config.control_panel.keys.toggle,
          &config.osd.keys.console_toggle,
        };

      ImGui::BeginGroup ();
      for ( auto& keybind : keybinds )
      {
        ImGui::Text ( "%s:  ",
                        keybind->bind_name );
      }
      ImGui::EndGroup   ();
      ImGui::SameLine   ();
      ImGui::BeginGroup ();
      for ( auto& keybind : keybinds )
      {
        Keybinding  (   keybind, keybind->param );
      }
      ImGui::EndGroup   ();

      // Never allow this to be unbound, revert back to Ctrl+Shift+Backspace if necessary.
      //
      if (config.control_panel.keys.toggle.masked_code == 0)
      {
        config.control_panel.keys.toggle.ctrl  = true;
        config.control_panel.keys.toggle.alt   = false;
        config.control_panel.keys.toggle.shift = true;
        config.control_panel.keys.toggle.vKey  = VK_BACK;
        config.control_panel.keys.toggle.update ();
        config.control_panel.keys.toggle.param->store (config.control_panel.keys.toggle.human_readable);
      }

      if (!config.compatibility.disallow_ll_keyhook && (config.input.keyboard.needsLowLevelKeyboardHook () == false || SK_Input_HasInstalledLowLevelKeyboardHook ()))
      {
        ImGui::SeparatorText  ("特殊按鍵");
        ImGui::TreePush       ("");

        bool changed = false;

        config.input.keyboard.enable_win_key =
          std::min (1, std::max (-1, config.input.keyboard.enable_win_key));

        config.input.keyboard.enable_alt_tab =
          std::min (1, std::max (-1, config.input.keyboard.enable_alt_tab));

        int enable_alt_tab = config.input.keyboard.enable_alt_tab + 1;
        int enable_win_key = config.input.keyboard.enable_win_key + 1;

        changed |= ImGui::Combo ("Windows 鍵###Windows Key", &enable_win_key, "遊戲預設行為\0阻擋\0允許\0\0", 3);
        changed |= ImGui::Combo ("Alt + Tab",   &enable_alt_tab, "遊戲預設行為\0阻擋\0允許\0\0", 3);

        bool adhd_pacing =
          (config.input.keyboard.alt_tab_adhd_pace > 0);

        if (config.input.keyboard.enable_alt_tab != SK_Disabled)
      {
        ImGui::SameLine ();

        if (ImGui::Checkbox ("Alt+Tab 頻率限制 (ADHD Pacing)###ADHD Pacing", &adhd_pacing))
        {
          changed = true;

          config.input.keyboard.alt_tab_adhd_pace *= -1;

          if (adhd_pacing)
          {
            config.input.keyboard.alt_tab_adhd_pace =
              std::max (5000, config.input.keyboard.alt_tab_adhd_pace);
          }
        }

        if (adhd_pacing)
          ImGui::SetItemTooltip (ICON_FA_DIZZY " 自制力不夠的話，請改用 Alt+Shift+Tab。");

        float fSeconds =
          fabs (static_cast <float> (config.input.keyboard.alt_tab_adhd_pace) / 1000.0f);

        if (fSeconds > 0.0f)
        {
          ImGui::SameLine ();

          bool disabled =
            config.input.keyboard.alt_tab_adhd_pace <= 0;

          if (disabled)
            SK_ImGui_BeginDisabled ();

          if (ImGui::SliderFloat ("###AltTabPace", &fSeconds, 5.0f, 30.0f, "每 %3.1f 秒一次"))
          {
            config.input.keyboard.alt_tab_adhd_pace = (int)(round (1000.0 * fSeconds));
            changed = true;
          }

          if (disabled)
            SK_ImGui_EndDisabled ();
        }
      }

        static bool
            changed_once = false;
        if (changed)
        {   changed_once = true;

          // Implicit RawInput keyboard flags to set for windows key
          if (enable_win_key == 2) // Allow
               config.input.keyboard.prevent_no_hotkeys =  true;
          else config.input.keyboard.prevent_no_hotkeys = false;

          config.input.keyboard.enable_win_key = enable_win_key - 1;
          config.input.keyboard.enable_alt_tab = enable_alt_tab - 1;

          // Install potentially necessary hooks
          if (config.input.keyboard.needsLowLevelKeyboardHook ())
            SK_Input_InstallLowLevelKeyboardHook ();
          else
            SK_Input_UninstallLowLevelKeyboardHook ();

          config.utility.save_async ();
        }

        if (changed_once)
        {
          ImGui::PushStyleColor (ImGuiCol_Text, ImColor::HSV (.3f, .8f, .9f).Value);
          ImGui::BulletText     ("可能需要重新啟動遊戲");
          ImGui::PopStyleColor  ();
        }

        ImGui::TreePop ();
      }
      else if (config.compatibility.disallow_ll_keyhook)
      {
        ImGui::TreePush ("");
        ImGui::BulletText ("AutoHotkey 正在執行，因此無法使用這些功能");
        ImGui::TreePop  (  );
      }
      ImGui::TreePop (  );
    }

    // Gamepad debug menus
    static bool show_debug_option = false;

    if (bHasPlayStation)
      ImGui::SetNextItemOpen (true, ImGuiCond_Once);

    bool uncollapsed_gamepads =
      ImGui::CollapsingHeader ("遊戲手把###Gamepad", ImGuiTreeNodeFlags_AllowOverlap);

    bool hooks_changed = false;

    if (config.input.gamepad.hook_hid == false)
    {
      ImGui::SameLine        (    );
      ImGui::TextUnformatted ("\t");
      ImGui::SameLine        (    );

      if (ImGui::Checkbox ("Hook HID", &config.input.gamepad.hook_hid))
      {
        hooks_changed = true;
      }
    }

    if (config.input.gamepad.hook_dinput8 == false)
    {
      ImGui::SameLine        (    );
      ImGui::TextUnformatted ("\t");
      ImGui::SameLine        (    );

      if (ImGui::Checkbox ("Hook DirectInput 8", &config.input.gamepad.hook_dinput8))
      {
        hooks_changed = true;
      }
    }

    if (config.input.gamepad.hook_raw_input == false)
    {
      ImGui::SameLine        (    );
      ImGui::TextUnformatted ("\t");
      ImGui::SameLine        (    );

      if (ImGui::Checkbox ("Hook RawInput", &config.input.gamepad.hook_raw_input))
      {
        hooks_changed = true;
      }
    }

    if (config.input.gamepad.hook_windows_gaming == false)
    {
      ImGui::SameLine        (    );
      ImGui::TextUnformatted ("\t");
      ImGui::SameLine        (    );

      if (ImGui::Checkbox ("Hook Windows.Gaming.Input", &config.input.gamepad.hook_windows_gaming))
      {
        hooks_changed = true;
      }
    }

    if (config.input.gamepad.hook_winmm == false)
    {
      ImGui::SameLine        (    );
      ImGui::TextUnformatted ("\t");
      ImGui::SameLine        (    );

      if (ImGui::Checkbox ("Hook WinMM", &config.input.gamepad.hook_winmm))
      {
        hooks_changed = true;
      }
    }

    if (config.input.gamepad.hook_xinput == false)
    {
      ImGui::SameLine        (    );
      ImGui::TextUnformatted ("\t");
      ImGui::SameLine        (    );

      if (ImGui::Checkbox ("Hook XInput", &config.input.gamepad.hook_xinput))
      {
        hooks_changed = true;
      }
    }

    static bool restart_required = false;

    if (hooks_changed)
    {
      config.utility.save_async ();
      restart_required = true;
    }

    if (restart_required)
    {
      ImGui::SameLine        (    );
      ImGui::TextUnformatted ("\t");
      ImGui::SameLine        (    );
      ImGui::BulletText      ("需要重新啟動遊戲");
    }

  //SK_ImGui_ProcessGamepadStatusBar (true);

    if (uncollapsed_gamepads)
    {
      ImGui::TreePush      ("");

      ImGui::Columns        (2);
      if (config.input.gamepad.hook_xinput)
      {
        ImGui::Checkbox          ("介面觸覺回饋###Haptic UI Feedback", &config.input.gamepad.haptic_ui);

        if (ImGui::BeginItemTooltip ())
        {
          ImGui::TextUnformatted ("用手把操作 SK 控制面板時震動");
          ImGui::Separator       ();
          ImGui::BulletText      ("可以快速分辨遊戲收不到手把輸入，是不是因為控制面板正在攔截。");
          ImGui::EndTooltip      ();
        }

        if (config.input.gamepad.xinput.hook_setstate)
        {
          ImGui::SameLine        ();
          ImGui::Checkbox        ("停用「所有」震動###Disable ALL Rumble", &config.input.gamepad.disable_rumble);

          if (ImGui::BeginItemTooltip ())
          {
            ImGui::TextUnformatted ("禁止「遊戲」使用手把震動");
            ImGui::Separator       ();
            ImGui::BulletText      ("部分遊戲的震動會影響效能，而且無法在遊戲內關閉...");
            ImGui::EndTooltip      ();
          }
        }
      }

      ImGui::NextColumn ();

#if 0
      if (config.input.gamepad.hook_xinput)
      {
        ImGui::Checkbox ("Rehook XInput", &config.input.gamepad.rehook_xinput); ImGui::SameLine ();

        if (ImGui::BeginItemTooltip ())
        {
          ImGui::TextColored (ImVec4 (1.f, 1.f, 1.f, 1.f),
                              "偵測到第三方 hook 時重新安裝輸入 hook。");
          ImGui::Separator   ();
          ImGui::BulletText  ("可能改善與 x360ce 的相容性，但需要重新啟動遊戲。");
          ImGui::EndTooltip  ();
        }
      }
#else
      config.utility.save_async_if (
        ImGui::Checkbox ("HID 通知###HID Notifications", &config.input.gamepad.hid.always_show_attach)
      );

      if (ImGui::BeginItemTooltip ())
      {
        ImGui::TextColored (ImVec4 (1.f, 1.f, 1.f, 1.f),
                            "遊戲使用手把原生 (HID class) 協定時顯示通知。");
        ImGui::Separator   ();
        ImGui::BulletText  ("如果 Steam Input、DS4Windows 等軟體與原生輸入衝突，一律會顯示通知。");
        ImGui::EndTooltip  ();
      }
#endif

      ImGui::SameLine      ();
      ImGui::SeparatorEx   (ImGuiSeparatorFlags_Vertical);
      ImGui::SameLine      ();

      ImGui::TextColored   (ImVec4 (1.f, 0.f, 0.f, 1.f), ICON_FA_BAN);
      ImGui::SameLine      ();

      if (ImGui::BeginMenu ("阻擋手把輸入 API###Input_API_Select"))
      {
        static bool _need_restart = false;

        ImGui::BeginGroup      ();
        if (ImGui::Checkbox (ICON_FA_XBOX " XInput", &config.input.gamepad.xinput.blackout_api))
        {
          SK_Win32_NotifyDeviceChange (!config.input.gamepad.xinput.blackout_api, !config.input.gamepad.disable_hid);

          _need_restart = true;
        }
        if (ImGui::BeginItemTooltip ())
        {
          ImGui::TextUnformatted ("遊戲原生支援非 Xbox 手把時，可以考慮阻擋 XInput。");
          ImGui::Separator       ();
          ImGui::BulletText      ("使用 DS4Windows 之類的軟體時，阻擋 XInput 可避免重複輸入。");
          ImGui::BulletText      ("阻擋 XInput 可能讓遊戲改用你手把原本的按鍵圖示。");
          ImGui::Separator       ();
          ImGui::TextUnformatted ("阻擋 XInput 後「可能」需要重新啟動遊戲。");
          ImGui::EndTooltip      ();
        }

        if (ImGui::Checkbox (ICON_FA_USB " HID",    &config.input.gamepad.disable_hid))
        {
          SK_Win32_NotifyDeviceChange (!config.input.gamepad.xinput.blackout_api, !config.input.gamepad.disable_hid);

          _need_restart = true;
        }
        if (ImGui::BeginItemTooltip ())
        {
          ImGui::TextUnformatted ("有些遊戲同時支援 HID 與 XInput，但 XInput 的功能比較多...");
          ImGui::Separator       ();
          ImGui::BulletText      ("阻擋 HID 可避免重複輸入。");
          ImGui::BulletText      ("阻擋 HID 通常會讓遊戲顯示 Xbox 按鍵圖示。");
          ImGui::Separator       ();
          ImGui::TextUnformatted ("阻擋 HID 後「可能」需要重新啟動遊戲。");
          ImGui::EndTooltip      ();
        }

#if 0
        if (ImGui::Checkbox (ICON_FA_WINDOWS " WinMM", &config.input.gamepad.disable_winmm))
        {
          SK_Win32_NotifyDeviceChange (!config.input.gamepad.xinput.blackout_api, !config.input.gamepad.disable_hid);

          _need_restart = true;

          config.utility.save_async ();
        }

        bool disable_dinput = 
          config.input.gamepad.dinput.block_enum_devices || 
          config.input.gamepad.dinput.blackout_gamepads;

        if (ImGui::Checkbox (ICON_FA_WINDOWS " DirectInput", &disable_dinput))
        {
          config.input.gamepad.dinput.blackout_gamepads  = disable_dinput;
          config.input.gamepad.dinput.block_enum_devices = disable_dinput;

          SK_Win32_NotifyDeviceChange (!config.input.gamepad.xinput.blackout_api, !config.input.gamepad.disable_hid);

          _need_restart = true;

          config.utility.save_async ();
        }
#endif

        if (ImGui::Checkbox (ICON_FA_STEAM " Steam", &config.input.gamepad.steam.disabled_to_game))
        {
          _need_restart = true;
        }
        ImGui::SetItemTooltip ("開發中功能：   "
          "如果 Steam Input 啟用中又被阻擋，你可能完全收不到手把輸入。");

        ImGui::EndGroup ( );

        if (_need_restart)
        {
          ImGui::PushStyleColor (ImGuiCol_Text, ImColor::HSV (.3f, .8f, .9f).Value);
          ImGui::BulletText     ("可能需要重新啟動遊戲");
          ImGui::PopStyleColor  ();
        }
        ImGui::EndMenu  ( );
      }

      ImGui::NextColumn ( );
      ImGui::Columns    (1);

      ImGui::Separator  ( );

      bool connected [XUSER_MAX_COUNT] = {
        SK_XInput_WasLastPollSuccessful (0), SK_XInput_WasLastPollSuccessful (1),
        SK_XInput_WasLastPollSuccessful (2), SK_XInput_WasLastPollSuccessful (3)
      };

      if (config.input.gamepad.hook_xinput)
      {
        ImGui::Columns (2);

        ImGui::Text ("介面操作手把:\t"); ImGui::SameLine ();

        int *ui_slot =
          (int *)&config.input.gamepad.xinput.ui_slot;

        if (config.input.gamepad.xinput.ui_slot != 4)
        {
          if ( ( connected [0] + connected [1] +
                 connected [2] + connected [3] )
                  || SK_HID_PlayStationControllers.empty () )
          {
            ImGui::RadioButton (
              SK_FormatString (
                (! SK_HID_PlayStationControllers.empty ()) ?
                "自動 (" ICON_FA_PLAYSTATION "/" ICON_FA_XBOX " "
                                          ICON_FA_GAMEPAD " %d)##XInputSlot":
                "自動 (" ICON_FA_XBOX " " ICON_FA_GAMEPAD " %d)##XInputSlot",
                  config.input.gamepad.xinput.ui_slot).c_str (),
                                              ui_slot, *ui_slot);
          }
          else
          {
            ImGui::RadioButton (
              "自動 (" ICON_FA_PLAYSTATION " " ICON_FA_GAMEPAD ")##XInputSlot",
                                              ui_slot, *ui_slot);
          }
        }
        else
          ImGui::RadioButton (R"(自動###Auto##XInputSlot)",    ui_slot, 0);

        ImGui::SameLine    ();
        ImGui::RadioButton ("無###Nothing##XInputSlot",
                    (int *)&config.input.gamepad.xinput.ui_slot, 4);

        ImGui::SetItemTooltip ("設定選單只會回應鍵盤 / 滑鼠輸入");

        ImGui::NextColumn ( );

#if 0
        if (config.input.gamepad.xinput.ui_slot >= 0 && config.input.gamepad.xinput.ui_slot < 4)
        {
          ImGui::Checkbox ("Dynamic XInput " ICON_FA_GAMEPAD " 0", &config.input.gamepad.xinput.auto_slot_assign);

          ImGui::SetItemTooltip ("Automatically reassign slot 0 in response to gamepad input");
        }

        else
        {
#endif
          config.input.gamepad.xinput.auto_slot_assign = false;
#if 0
        }
#endif

        const bool bHasXbox =
          SK_ImGui_HasXboxController ();

        const char* szChordLabel =
          ( bHasPlayStation && bHasXbox ) ? "啟用手把組合鍵  (" ICON_FA_XBOX " / " ICON_FA_PLAYSTATION ")" :
          ( bHasPlayStation             ) ? "啟用手把組合鍵  ("                    ICON_FA_PLAYSTATION ")" :
          ( bHasXbox                    ) ? "啟用手把組合鍵  (" ICON_FA_XBOX ")"                           :
                                            "啟用手把組合鍵 (想像中的按鍵)";

        ImGui::Checkbox (szChordLabel, &config.input.gamepad.scepad.enhanced_ps_button);

        if (ImGui::BeginItemTooltip ())
        {
          if (config.input.gamepad.xinput.ui_slot > 3)
          {
            ImGui::TextUnformatted ("「介面操作手把」設為「無」時無法使用");
          }
          else
          {
            bool bHasHUDless =
              ( SK_GetCurrentRenderBackend ().api == SK_RenderAPI::D3D11 && ReadAcquire (&SK_D3D11_TrackingCount->Conditional) > 0 );

            if (bHasPlayStation)
              ImGui::TextUnformatted ("按住 Share/Select 或按 Caps Lock 可離開「控制面板獨占輸入模式」");
            else
              ImGui::TextUnformatted ("按住 Back 或按 Caps Lock 可離開「控制面板獨占輸入模式」");
            ImGui::Separator ();
            if (bHasPlayStation)
            {
              ImGui::BeginGroup ();
              ImGui::TextUnformatted (ICON_FA_PLAYSTATION);
              ImGui::Separator  ();
              ImGui::TextUnformatted (ICON_FA_PLAYSTATION " + Triangle");
              ImGui::TextUnformatted (ICON_FA_PLAYSTATION " + Square");
              ImGui::TextUnformatted (ICON_FA_PLAYSTATION " + Circle");
              ImGui::TextUnformatted (ICON_FA_PLAYSTATION " + Up");
              ImGui::TextUnformatted (ICON_FA_PLAYSTATION " + Down");
              ImGui::TextUnformatted (ICON_FA_PLAYSTATION " + Left");
              ImGui::TextUnformatted (ICON_FA_PLAYSTATION " + Right");
              ImGui::TextUnformatted (ICON_FA_PLAYSTATION " + Share");
              if (bHasHUDless)
              ImGui::TextUnformatted (ICON_FA_PLAYSTATION " + Start");
              ImGui::TextUnformatted (ICON_FA_PLAYSTATION " + L3");
              ImGui::TextUnformatted (ICON_FA_PLAYSTATION " + L1");
              ImGui::TextUnformatted (ICON_FA_PLAYSTATION " + R1");
              ImGui::EndGroup ();
              if (bHasXbox)
              {
                ImGui::SameLine    ();
                ImGui::SeparatorEx (ImGuiSeparatorFlags_Vertical);
                ImGui::SameLine    ();
              }
            }
            if (bHasXbox)
            {
              ImGui::BeginGroup ();
              ImGui::TextUnformatted (ICON_FA_XBOX);
              ImGui::Separator  ();
              ImGui::TextUnformatted (ICON_FA_XBOX " + Y");
              ImGui::TextUnformatted (ICON_FA_XBOX " + X");
              ImGui::TextUnformatted (ICON_FA_XBOX " + B");
              ImGui::TextUnformatted (ICON_FA_XBOX " + Up");
              ImGui::TextUnformatted (ICON_FA_XBOX " + Down");
              ImGui::TextUnformatted (ICON_FA_XBOX " + Left");
              ImGui::TextUnformatted (ICON_FA_XBOX " + Right");
              ImGui::TextUnformatted (ICON_FA_XBOX " + Back");
              if (bHasHUDless)
              ImGui::TextUnformatted (ICON_FA_XBOX " + Start");
              ImGui::TextUnformatted (ICON_FA_XBOX " + LS");
              ImGui::TextUnformatted (ICON_FA_XBOX " + LB");
              ImGui::TextUnformatted (ICON_FA_XBOX " + RB");
              ImGui::EndGroup ();
            }
            if (bHasXbox || bHasPlayStation)
            {
              ImGui::SameLine    ();
              ImGui::SeparatorEx (ImGuiSeparatorFlags_Vertical);
              ImGui::SameLine    ();
              ImGui::BeginGroup  ();
              ImGui::TextUnformatted ("開啟 / 關閉控制面板");
              ImGui::Separator   ();
              ImGui::TextUnformatted ("關閉無線手把電源");
              ImGui::TextUnformatted ("Alt + Tab 切到 App1  (按下時設定 App)");
              ImGui::TextUnformatted ("Alt + Tab 切到 App2  (按下時設定 App)");
              ImGui::TextUnformatted ("遊戲音量 +10%");
              ImGui::TextUnformatted ("遊戲音量 -10%");
              ImGui::TextUnformatted ("HDR 亮度 -10 nits");
              ImGui::TextUnformatted ("HDR 亮度 +10 nits");
              ImGui::TextUnformatted ("擷取螢幕畫面");
              if (bHasHUDless)
              ImGui::TextUnformatted ("擷取無 HUD 螢幕畫面");
              ImGui::TextUnformatted ("媒體播放 / 暫停");
              ImGui::TextUnformatted ("媒體上一首");
              ImGui::TextUnformatted ("媒體下一首");
              ImGui::EndGroup    ();
            }
          }
          ImGui::EndTooltip ();
        }

        ImGui::ItemSize ( ImVec2 (0.0f, 0.0f),
          ImGui::GetStyle ( ).FramePadding.y );

        SK_ImGui_ProcessGamepadStatusBar (true);
        ImGui::SameLine   ( );

        ImGui::NextColumn ( );
        ImGui::Columns    (2);

        if (! config.input.gamepad.xinput.blackout_api)
        {
          ImGui::Text     ("XInput 插槽:\t");
          ImGui::SameLine ();

          if (ImGui::BeginItemTooltip ())
          {
            ImGui::TextColored (ImVec4 (1.f, 1.f, 1.f, 1.f),
                                "在實體手把連接之前，以虛擬手把取代 (或停用) XInput 手把");
            ImGui::Separator   ();
            ImGui::BulletText  ("佔位 (勾選) 插槽：適合不支援手把熱插拔的遊戲");
            ImGui::BulletText  ("停用 (紅色按鈕) 插槽：適合 Steam Input 與 DS4Windows 同時模擬 XInput 的情況");
            ImGui::Separator   ();
            ImGui::BulletText  ("兩者都可能改善會輪詢未連接手把的遊戲效能");
            ImGui::EndTooltip  ();
          }

          auto XInputPlaceholderCheckbox = [](const char* szName, DWORD dwIndex)
          {
            bool disable_slot =
              config.input.gamepad.xinput.disable [dwIndex];

            bool placehold_slot =
              config.input.gamepad.xinput.placehold [dwIndex];

            int state = 0;

            if      (  disable_slot) state = 2;
            else if (placehold_slot) state = 1;
            else                     state = 0;

            const bool want_capture =
              SK_ImGui_WantGamepadCapture ();

            if (disable_slot)
            {
              ImGui::PushStyleColor (ImGuiCol_FrameBgActive,  ImVec4 (1.0f, 0.1f, 0.1f, 1.0f));
              ImGui::PushStyleColor (ImGuiCol_FrameBgHovered, ImVec4 (0.9f, 0.4f, 0.4f, 1.0f));
              ImGui::PushStyleColor (ImGuiCol_FrameBg,        ImVec4 (1.0f, 0.1f, 0.1f, 1.0f));
              ImGui::PushStyleColor (ImGuiCol_CheckMark,      ImVec4 (0.0f, 0.0f, 0.0f, 1.0f));
            }

            else if (want_capture)
            {
              ImGui::PushStyleColor (ImGuiCol_FrameBgActive,  ImVec4 (1.0f, 1.0f, 0.1f, 1.0f));
              ImGui::PushStyleColor (ImGuiCol_FrameBgHovered, ImVec4 (0.9f, 0.9f, 0.4f, 1.0f));
              ImGui::PushStyleColor (ImGuiCol_FrameBg,        ImVec4 (1.0f, 1.0f, 0.1f, 1.0f));
              ImGui::PushStyleColor (ImGuiCol_CheckMark,      ImVec4 (0.0f, 0.0f, 0.0f, 1.0f));
            }

            if (ImGui::Checkbox (szName, &placehold_slot))
            {
              switch (++state % 3)
              {
                case 0:
                  config.input.gamepad.xinput.placehold [dwIndex] = false;
                  config.input.gamepad.xinput.disable   [dwIndex] = false;
                  break;
                case 1:
                  config.input.gamepad.xinput.placehold [dwIndex] =  true;
                  config.input.gamepad.xinput.disable   [dwIndex] = false;
                  break;
                case 2:
                  config.input.gamepad.xinput.placehold [dwIndex] = false;
                  config.input.gamepad.xinput.disable   [dwIndex] =  true;
                  break;
              }

              if (state != 2)
              {
                SK_Win32_NotifyDeviceChange ();
              }
            }

            if (disable_slot || want_capture)
            {
              ImGui::PopStyleColor (4);
            }

            if (ImGui::BeginItemTooltip ())
            {
              const SK_XInput_PacketJournal journal =
                  SK_XInput_GetPacketJournal (dwIndex);

              ImGui::BeginGroup      ( );
              ImGui::TextUnformatted ("裝置狀態: ");
              ImGui::TextUnformatted ("佔位: ");
              ImGui::EndGroup        ( );
              ImGui::SameLine        ( );
              ImGui::BeginGroup      ( );
              if (config.input.gamepad.xinput.disable [dwIndex])
                ImGui::TextColored   (ImVec4 (1.0f, 0.1f, 0.1f, 1.0f), "已停用");
              else if (SK_ImGui_WantGamepadCapture ())
                ImGui::TextColored   (ImVec4 (1.0f, 1.0f, 0.1f, 1.0f), "已阻擋");
              else
                ImGui::TextColored   (ImVec4 (0.1f, 1.0f, 0.1f, 1.0f), "已啟用");

              if (config.input.gamepad.xinput.placehold [dwIndex])
              {
                if (SK_XInput_Holding (dwIndex))
                  ImGui::TextColored  (ImVec4 ( 0.1f,  1.0f,  0.1f, 1.0f), "已啟用且作用中");
                else
                  ImGui::TextColored  (ImVec4 (0.75f, 0.75f, 0.75f, 1.0f), "已啟用");
              }

              else
                  ImGui::TextColored  (ImVec4 ( 0.5f,  0.5f,  0.5f, 1.0f), "N/A");
              ImGui::EndGroup         ( );
              ImGui::Separator        ( );
              if (config.input.gamepad.xinput.placehold [dwIndex] && journal.packet_count.virt > 0)
              {
                ImGui::TextColored    (ImColor (255, 255, 255), "硬體封包序列");
                ImGui::TextColored    (ImColor (160, 160, 160), "(上次: %lu | 目前: %lu)",
                                       journal.sequence.last, journal.sequence.current);
                ImGui::Separator      ( );
                ImGui::Columns        (2, nullptr, false);
                ImGui::TextColored    (ImColor (255, 165, 0), "虛擬封包..."); ImGui::NextColumn ();
                ImGui::Text           ("%+07li", journal.packet_count.virt);         ImGui::NextColumn ();
                ImGui::TextColored    (ImColor (127, 255, 0), "實體封包...");    ImGui::NextColumn ();
                ImGui::Text           ("%+07li", journal.packet_count.real);
                ImGui::Columns        (1);
              }

              else
              {
                ImGui::BulletText     ("已處理輸入:\t%lu", journal.packet_count.real);
              }

              ImGui::EndTooltip       ( );
            }
          };

          XInputPlaceholderCheckbox (ICON_FA_GAMEPAD " 0", 0); ImGui::SameLine ();
          XInputPlaceholderCheckbox (ICON_FA_GAMEPAD " 1", 1); ImGui::SameLine ();
          XInputPlaceholderCheckbox (ICON_FA_GAMEPAD " 2", 2); ImGui::SameLine ();
          XInputPlaceholderCheckbox (ICON_FA_GAMEPAD " 3", 3);
        }

        int ls_inversion = (config.input.gamepad.xinput.invert_lx ? 1 : 0) +
                           (config.input.gamepad.xinput.invert_ly ? 2 : 0);
        int rs_inversion = (config.input.gamepad.xinput.invert_rx ? 1 : 0) +
                           (config.input.gamepad.xinput.invert_ry ? 2 : 0);

        static bool axial_remap =
          ( ls_inversion != 0 ||
            rs_inversion != 0 ||
            config.input.gamepad.xinput.swap_sticks );

        bool changed = false;

        ImGui::Separator ();

        const auto remap_button_y =
          ImGui::GetCursorPosY ();

        if (ImGui::Checkbox ("重新對應類比搖桿###Remap Analog Sticks", &axial_remap))
        {
          if (! axial_remap)
          {
            config.input.gamepad.xinput.swap_sticks = false;

            ls_inversion = 0;
            rs_inversion = 0;
            changed      = true;
          }
        }

        ImGui::SetItemTooltip (
          "適用於 Xbox 手把，以及在原生支援或使用「Xbox 模式」的遊戲中的 PlayStation 手把 (USB)"
        );

        if (axial_remap)
        {
          const float item_spacing_x = ImGui::GetStyle ().ItemSpacing.x;
          const float combo_width    = item_spacing_x * 2 +
                     ImGui::CalcTextSize ("X 軸反轉 \t").x;

          ImGui::SameLine     (0.0f, item_spacing_x * 3);
          changed |=
          ImGui::Checkbox     ("左右互換###Swap Left / Right",
            &config.input.gamepad.xinput.swap_sticks);
          ImGui::TreePush     ("");
          ImGui::PushItemWidth(combo_width);
          ImGui::BeginGroup   (  );
          changed |=
          ImGui::Combo        ("左###Left##LeftStickRemap",  &ls_inversion,
            "一般\0X 軸反轉\0Y 軸反轉\0完全反轉\0\0", 4);
          ImGui::EndGroup     (  );
          ImGui::SameLine     (0.0f, item_spacing_x * 2);
          ImGui::BeginGroup   (  );
          changed |=
          ImGui::Combo        ("右###Right##RightStickRemap", &rs_inversion,
            "一般\0X 軸反轉\0Y 軸反轉\0完全反轉\0\0", 4);
          ImGui::EndGroup     (  );
          ImGui::PopItemWidth (  );
          ImGui::TreePop      (  );
        }

        if (changed)
        {
          config.input.gamepad.xinput.invert_lx = (ls_inversion & 0x1) != 0;
          config.input.gamepad.xinput.invert_ly = (ls_inversion & 0x2) != 0;
          config.input.gamepad.xinput.invert_rx = (rs_inversion & 0x1) != 0;
          config.input.gamepad.xinput.invert_ry = (rs_inversion & 0x2) != 0;

          config.utility.save_async ();
        }

        ImGui::NextColumn ( );
        ImGui::NextColumn ( );
        ImGui::NextColumn ( );
        ImGui::SetCursorPosY (remap_button_y);

        if (ImGui::Checkbox ("互換 A 與 B 鍵###Swap A and B Buttons", &config.input.gamepad.xinput.swap_a_b))
        {
          changed = true;
        }

        ImGui::SetItemTooltip (
          "適用於 Xbox 手把，以及在原生支援或使用「Xbox 模式」的遊戲中的 PlayStation 手把 (USB)"
        );

        ImGui::SameLine      (              );
        ImGui::SetCursorPosY (remap_button_y);

        if (ImGui::Checkbox ("互換 X 與 Y 鍵###Swap X and Y Buttons", &config.input.gamepad.xinput.swap_x_y))
        {
          changed = true;
        }

        ImGui::SetItemTooltip (
          "適用於 Xbox 手把，以及在原生支援或使用「Xbox 模式」的遊戲中的 PlayStation 手把 (USB)"
        );
        ImGui::Columns    (1);

        ////ImGui::BeginGroup ();
        ////ImGui::Text       (" Slot Redistribution ");
        ////auto slots =
        ////  (int *)config.input.gamepad.xinput.assignment;
        ////ImGui::SameLine   ();
        ////ImGui::InputInt4  ("###Slot Remapping", slots);
        ////ImGui::EndGroup   ();

        ImGui::Separator ( );
      }

      SK_HID_PlayStationDevice *pNewestInput = nullptr;

      if (bHasPlayStation)
      {
        ImGui::PushStyleColor (ImGuiCol_Header,        ImVec4 (0.90f, 0.40f, 0.40f, 0.45f));
        ImGui::PushStyleColor (ImGuiCol_HeaderHovered, ImVec4 (0.90f, 0.45f, 0.45f, 0.80f));
        ImGui::PushStyleColor (ImGuiCol_HeaderActive,  ImVec4 (0.87f, 0.53f, 0.53f, 0.80f));

        if (ImGui::CollapsingHeader ("PlayStation 手把  (DualShock 3/4 / DualSense)###PlayStation  (DualShock 3/4 / DualSense)", ImGuiTreeNodeFlags_DefaultOpen))
        {
          config.input.gamepad.hid.calc_latency = true;

          ImGui::TreePush ("");

          bool bBluetooth  = false;
          bool bDualSense  = false;
          bool bDualShock4 = false;
          
          UINT64 last_input = 0;

          for ( auto& ps_controller : SK_HID_PlayStationControllers )
          {
            if (! ps_controller.bConnected)
              continue;

            if (ps_controller.xinput.last_active > last_input)
            {
              pNewestInput = &ps_controller;
              last_input   = pNewestInput->xinput.last_active;
            }

            bBluetooth  |= ps_controller.bBluetooth;
            bDualSense  |= ps_controller.bDualSense;
            bDualShock4 |= ps_controller.bDualShock4;
          }

          ImGui::BeginGroup ();
          for ( auto& ps_controller : SK_HID_PlayStationControllers )
          {
            if (! ps_controller.bConnected)
              continue;

            if (&ps_controller == pNewestInput)
              ImGui::BulletText ("%s", "");
            else
              ImGui::TextUnformatted (" ");
          }
          ImGui::EndGroup   ();
          ImGui::SameLine   ();
          ImGui::BeginGroup ();
          for ( auto& ps_controller : SK_HID_PlayStationControllers )
          {
            if (! ps_controller.bConnected)
              continue;

            ImGui::TextUnformatted ( ps_controller.bBluetooth ? ICON_FA_BLUETOOTH
                                                              : ICON_FA_USB );
          }
          ImGui::EndGroup   ();
          ImGui::SameLine   ();
          ImGui::BeginGroup ();
          for ( auto& ps_controller : SK_HID_PlayStationControllers )
          {
            if (! ps_controller.bConnected)
              continue;

            switch (ps_controller.pid)
            {
              case SK_HID_PID_DUALSHOCK3:
                ImGui::TextUnformatted ("SONY DUALSHOCK®3 Controller ");
                break;
              case SK_HID_PID_DUALSHOCK4:
                ImGui::TextUnformatted ("SONY DUALSHOCK®4 Controller ");
                break;
              case SK_HID_PID_DUALSHOCK4_REV2:
                ImGui::TextUnformatted ("SONY DUALSHOCK®4 Rev. 2 Controller ");
                break;
              case SK_HID_PID_DUALSENSE:
                ImGui::TextUnformatted ("SONY DualSense® Controller ");
                break;
              case SK_HID_PID_DUALSENSE_EDGE:
                ImGui::TextUnformatted ("SONY DualSense Edge™ Controller ");
                break;
              default:
                ImGui::Text ("%ws ", ps_controller.wszProduct);
                break;
            }

            if (*ps_controller.wszSerialNumber != L'\0')
            {
              ImGui::SetItemTooltip ( "序號 # %wc%wc:%wc%wc:%wc%wc:%wc%wc:%wc%wc:%wc%wc",
                (unsigned short)ps_controller.wszSerialNumber [ 0], (unsigned short)ps_controller.wszSerialNumber [ 1],
                (unsigned short)ps_controller.wszSerialNumber [ 2], (unsigned short)ps_controller.wszSerialNumber [ 3],
                (unsigned short)ps_controller.wszSerialNumber [ 4], (unsigned short)ps_controller.wszSerialNumber [ 5],
                (unsigned short)ps_controller.wszSerialNumber [ 6], (unsigned short)ps_controller.wszSerialNumber [ 7],
                (unsigned short)ps_controller.wszSerialNumber [ 8], (unsigned short)ps_controller.wszSerialNumber [ 9],
                (unsigned short)ps_controller.wszSerialNumber [10], (unsigned short)ps_controller.wszSerialNumber [11]
              );
            }
          }
          ImGui::EndGroup   ();
          ImGui::SameLine   ();
          ImGui::BeginGroup ();

          static concurrency::concurrent_unordered_map <SK_HID_PlayStationDevice*, FrameHistory*> frame_histories;

          for ( auto& ps_controller : SK_HID_PlayStationControllers )
          {
            if (! frame_histories.count (&ps_controller))
                  frame_histories       [&ps_controller] = new FrameHistory {};

            auto& history =
              frame_histories [&ps_controller];

            if (! ps_controller.bConnected)
            {
              if ( history->tail     != 0   &&
                   history->avg      != 0.0 &&
                   history->last_avg != 0.0 )
              {
                memset (history, 0, sizeof (FrameHistory));

                ps_controller.latency.last_ack = 0;
              }

              continue;
            }

            const auto ping =
              ps_controller.latency.ping;

            if ( ping > 0 &&
                 ping < 500 * SK_QpcTicksPerMs )
            {
              const auto qpcNow =
                SK_QueryPerf ().QuadPart;

              history->insertSample (
                qpcNow, static_cast <double> (ping) /
                        static_cast <double> (SK_QpcTicksPerMs) );

              history->last_avg =
                std::max ( 0.000001, history->getAvg (qpcNow)  +
                                     history->last_avg * 3.0 ) / 4.0;

              ImGui::Text (" 延遲: %5.2f ms ", history->last_avg);
            }

            else
            {
              if (ps_controller.bBluetooth && ps_controller.bSimpleMode)
              {
                ImGui::Text (" 延遲:  ??  (" ICON_FA_BLUETOOTH ") ");
                ImGui::SetItemTooltip (
                  "手把處於唯讀模式，無法測量延遲。"
                );
              }

              else
              {
                ImGui::TextUnformatted (" ");
              }

              // Restart latency tests if timing is suspiciously wrong.
              ps_controller.latency.last_ack = 0;
            }
          }
          ImGui::EndGroup   ();
          ImGui::SameLine   ();
          ImGui::BeginGroup ();
          for ( auto& ps_controller : SK_HID_PlayStationControllers )
          {
            if (! ps_controller.bConnected)
              continue;

            if (ps_controller.latency.pollrate != nullptr)
            {
              const double dMean =
                ps_controller.latency.pollrate->calcMean ();

              ImGui::Text   ( " 回報率: %6.0f Hz",
                                1000.0 / dMean );

              // Something's wrong, we're not getting data anymore, so just mark this
              //   as disconnected.
              if (std::isinf (dMean))
              {
                ps_controller.bConnected = false;

                SK_LOGs0 ( L"InputMgr.",
                           L"Controller has had no reporting samples in 1 "
                           L"second, assuming it is disconnected." );
              }
            }

            else
              ImGui::TextUnformatted
                            ( " " );
          }
          ImGui::EndGroup   ();
          ImGui::SameLine   ();
          ImGui::BeginGroup ();
          for ( auto& ps_controller : SK_HID_PlayStationControllers )
          {
            if (! ps_controller.bConnected)
              continue;
  
            ImGui::PushID (ps_controller.wszDevicePath);
            switch        (ps_controller.battery.state)
            {
              default:
              case SK_HID_PlayStationDevice::Charging:
              case SK_HID_PlayStationDevice::Discharging:
              {
                SK_HID_PlayStationDevice::battery_s *pBatteryState =
                  (SK_HID_PlayStationDevice::battery_s *)&ps_controller.battery;

                static const char* szBatteryLevels [] = {
                  ICON_FA_BATTERY_EMPTY,
                  ICON_FA_BATTERY_QUARTER,
                  ICON_FA_BATTERY_HALF,
                  ICON_FA_BATTERY_THREE_QUARTERS,
                  ICON_FA_BATTERY_FULL
                };

                static ImColor battery_colors [] = {
                  ImColor::HSV (0.0f, 1.0f, 1.0f), ImColor::HSV (0.1f, 1.0f, 1.0f),
                  ImColor::HSV (0.2f, 1.0f, 1.0f), ImColor::HSV (0.3f, 1.0f, 1.0f),
                  ImColor::HSV (0.4f, 1.0f, 1.0f)
                };

                const int batteryLevel =
                  (pBatteryState->percentage > 70.0f) ? 4 :
                  (pBatteryState->percentage > 50.0f) ? 3 :
                  (pBatteryState->percentage > 30.0f) ? 2 :
                  (pBatteryState->percentage > 10.0f) ? 1 : 0;

                auto batteryColor =
                  battery_colors [batteryLevel];

                if (batteryLevel <= 1)
                {
                  batteryColor.Value.w =
                    static_cast <float> (
                      0.5 + 0.4 * std::cos (3.14159265359 *
                        (static_cast <double> (SK::ControlPanel::current_time % 2250) / 1125.0))
                    );
                }

                ImVec2 vButtonOrigin =
                  ImGui::GetCursorPos ();

                ImGui::BeginGroup ();
                ImGui::TextColored ( batteryColor, "%hs",
                    szBatteryLevels [batteryLevel]
                );

                ImGui::SameLine ();

                if (pBatteryState->state == SK_HID_PlayStationDevice::Discharging)
                  ImGui::Text ("%3.0f%% " ICON_FA_ARROW_DOWN, pBatteryState->percentage);
                else if (pBatteryState->state == SK_HID_PlayStationDevice::Charging)
                  ImGui::Text ("%3.0f%% " ICON_FA_ARROW_UP,   pBatteryState->percentage);
                else
                  ImGui::Text ("%3.0f%% ",                    pBatteryState->percentage);

                ImGui::EndGroup ();

                if (ps_controller.bBluetooth)
                {
                  ImVec2 vButtonEnd =
                         vButtonOrigin + ImGui::GetItemRectSize ();

                  ImGui::SetCursorPos                                       (vButtonOrigin);
                  ImGui::InvisibleButton ("###GamepadPowerOff", vButtonEnd - vButtonOrigin);

                  if (SK_ImGui_IsItemClicked ())
                  {
                    ImGui::ClearActiveID   ( );
                    SK_DeferCommand (
                      SK_FormatString ("Input.Gamepad.PowerOff %llu", ps_controller.ullHWAddr).c_str ()
                    );
                  }

                  else if (SK_ImGui_IsItemRightClicked ())
                  {
                    ImGui::ClearActiveID   ( );
                    ImGui::OpenPopup       ("PowerManagementMenu");
                  }

                  else if (ImGui::BeginItemTooltip ())
                  {
                    ImGui::BeginGroup      ( );
                    ImGui::TextColored     ( ImColor::HSV (0.18f, 0.88f, 0.94f),
                                               "左鍵點擊" );
                    ImGui::TextColored     ( ImColor::HSV (0.18f, 0.88f, 0.94f),
                                               "右鍵點擊" );
                    ImGui::EndGroup        ( );
                    ImGui::SameLine        ( );
                    ImGui::BeginGroup      ( );
                    ImGui::TextUnformatted ( " 關閉手把電源" );
                    ImGui::TextUnformatted ( " 電源管理" );
                    ImGui::EndGroup        ( );
                    ImGui::EndTooltip      ( );
                  }

                  if (ImGui::BeginPopup ("PowerManagementMenu"))
                  {
                    if ( ps_controller.pid == SK_HID_PID_DUALSENSE  ||
                         ps_controller.pid == SK_HID_PID_DUALSENSE_EDGE )
                    {
                      //ImGui::SameLine    ();
                      //ImGui::SeparatorEx (ImGuiSeparatorFlags_Vertical);
                      //ImGui::SameLine    ();

                      config.utility.save_async_if (
                        ImGui::Checkbox ("省電模式###Power Saving Mode", &config.input.gamepad.scepad.power_save_mode)
                      );

                      ImGui::SetItemTooltip ("降低陀螺儀與觸控板的輪詢頻率以節省電力。");
                    }

                    config.utility.save_async_if (
                      ImGui::SliderFloat ("電量過低警告###Critical Battery Level", &config.input.gamepad.low_battery_percent, 0.0f, 45.0f, "剩餘 %3.0f%%")
                    );

                    if (ImGui::BeginItemTooltip ())
                    {
                      ImGui::TextUnformatted ("PlayStation 手把電量過低時顯示警告通知。");
                      ImGui::Separator       ();
                      ImGui::BulletText      ("只有在手把使用電池供電時才會顯示警告。");
                      ImGui::BulletText      ("設為 0%% 即可停用警告");
                      ImGui::EndTooltip      ();
                    }
                    ImGui::EndPopup ();
                  }
                }
              } break;
            }
            ImGui::PopID ();
          }

          ImGui::EndGroup   (  );
          ImGui::Separator  (  );
          ImGui::BeginGroup (  );

          if (bDualSense && ((! bHasBluetooth) || (! bHasSimpleBluetooth) || bHasNonBluetooth))
            ImGui::Checkbox ("靜音鍵套用到「遊戲」###Apply Mute Button to -Game-", &config.input.gamepad.scepad.mute_applies_to_game);

          ImGui::EndGroup   ();

          if (config.input.gamepad.hook_xinput)
          {
            ImGui::SameLine    ();
            ImGui::SeparatorEx (ImGuiSeparatorFlags_Vertical);
            ImGui::SameLine    ();

            ImGui::BeginGroup  ();
            if (ImGui::Checkbox("Xbox 模式###Xbox Mode", &config.input.gamepad.xinput.emulate))
            {
              if (config.input.gamepad.xinput.emulate)
              {
                SK_Win32_NotifyDeviceChange (true, false);

                if (config.input.gamepad.xinput.blackout_api)
                {
                  SK_ImGui_WarningWithTitle (
                    L"XInput was being blocked to the game; it must be unblocked"
                    L" for Xbox mode to work.\r\n\r\n\t"
                    L"* A game restart may be required",
                      L"XInput Has Been Unblocked"
                  );

                  config.input.gamepad.xinput.blackout_api = false;
                }

                config.input.gamepad.xinput.disable   [0] = false;
                config.input.gamepad.xinput.placehold [0] = true;
              }

              else
              {
                SK_Win32_NotifyDeviceChange (false, true);
              }

              config.utility.save_async ();
            }

            if (ImGui::BeginItemTooltip ())
            {
              ImGui::TextUnformatted ("讓只支援 Xbox 手把的遊戲也能使用 PlayStation 手把");
              ImGui::Separator       ();
              ImGui::BulletText      ("完整支援 DualSense 與 DualShock 4 (USB 與藍牙)");
              ImGui::BulletText      ("有限度支援 DualShock 3");
              ImGui::Separator       ();
              ImGui::BulletText      ("所有 PlayStation 手把都會對應到 Xbox 手把插槽 0");

              // Has the game ever tried to poll XInput slot 0?
              //
              //   * If not, maybe it thinks no Xbox controllers are connected.
              //
              if (! ReadAcquire (&SK_XInput_Backend->reads [0]))
                ImGui::BulletText    ("可能需要重新啟動遊戲");

              ImGui::EndTooltip      ();
            }

            if (config.input.gamepad.xinput.emulate)
            {
              ImGui::SameLine        ();
              ImGui::PushItemWidth   (
                ImGui::GetStyle ().ItemSpacing.x +
                ImGui::CalcTextSize ("888.8% 死區 ").x
              );
              if (ImGui::SliderFloat (            "###XInput_Deadzone",
                                      &config.input.gamepad.xinput.deadzone,
                                       0.0f, 30.0f, "%4.1f%% 死區"))
              {
                config.input.gamepad.xinput.deadzone =
                  std::clamp (config.input.gamepad.xinput.deadzone, 0.0f, 100.0f);

                config.utility.save_async ();
              }
              ImGui::PopItemWidth    ();

              if (SK_ImGui_IsItemRightClicked ())
                show_debug_option = true;

              else
              {
                ImGui::SetItemTooltip ("為類比搖桿輸入套用死區 (" ICON_FA_XBOX " 模式)");
              }

              if (show_debug_option)
              {
                ImGui::SameLine ();
                ImGui::Checkbox ("除錯模式###Debug Mode",   &config.input.gamepad.xinput.debug);
              }
              //ImGui::TreePop  (  );
            }

            if (! config.input.gamepad.hook_hid)
            {
              ImGui::TextUnformatted (ICON_FA_EXCLAMATION_TRIANGLE " 必須啟用 HID hook 才能模擬震動。");
            }

            ImGui::EndGroup ();
          }

          if (config.input.gamepad.hook_hid && ((bDualSense || bDualShock4) && ((! bHasBluetooth) || (! bHasSimpleBluetooth) || bHasNonBluetooth)))
          {
            ImGui::SameLine    ();
            ImGui::SeparatorEx (ImGuiSeparatorFlags_Vertical);
            ImGui::SameLine    ();

            const bool bOverrideRGB =
              config.input.gamepad.scepad.led_color_r    >= 0 ||
              config.input.gamepad.scepad.led_color_g    >= 0 ||
              config.input.gamepad.scepad.led_color_b    >= 0 ||
              config.input.gamepad.scepad.led_brightness >= 0;

            const bool bDisableRGB =
              config.input.gamepad.scepad.led_color_r == 0 &&
              config.input.gamepad.scepad.led_color_g == 0 &&
              config.input.gamepad.scepad.led_color_b == 0;

            const int iOrigRGBSel = bOverrideRGB ? bDisableRGB ? 2 : 1 : 0;
                  int     iRGBSel = iOrigRGBSel;

            const bool bChangeRGB =
              ImGui::Combo ("###PS_RGB", &iRGBSel, "預設 RGB 燈光\0"
                                                   "自訂 RGB 燈光\0"
                                                   "關閉 RGB 燈光\0\0");

            if (bChangeRGB)
            {
              if (iRGBSel == 0)
              {
                config.input.gamepad.scepad.led_color_r    = std::min (-1, -abs (config.input.gamepad.scepad.led_color_r    + 1));
                config.input.gamepad.scepad.led_color_g    = std::min (-1, -abs (config.input.gamepad.scepad.led_color_g    + 1));
                config.input.gamepad.scepad.led_color_b    = std::min (-1, -abs (config.input.gamepad.scepad.led_color_b    + 1));
                config.input.gamepad.scepad.led_brightness = std::min (-1, -abs (config.input.gamepad.scepad.led_brightness + 1));
              }

              else if (iRGBSel == 1)
              {
                config.input.gamepad.scepad.led_color_r    = std::max (0, abs (config.input.gamepad.scepad.led_color_r   ) - 1);
                config.input.gamepad.scepad.led_color_g    = std::max (0, abs (config.input.gamepad.scepad.led_color_g   ) - 1);
                config.input.gamepad.scepad.led_color_b    = std::max (0, abs (config.input.gamepad.scepad.led_color_b   ) - 1);
                config.input.gamepad.scepad.led_brightness = std::max (0, abs (config.input.gamepad.scepad.led_brightness) - 1);

                // We need a non-zero value
                if (config.input.gamepad.scepad.led_color_r == 0 &&
                    config.input.gamepad.scepad.led_color_g == 0 &&
                    config.input.gamepad.scepad.led_color_b == 0)
                {
                  config.input.gamepad.scepad.led_color_r = 1;
                  config.input.gamepad.scepad.led_color_g = 1;
                  config.input.gamepad.scepad.led_color_b = 1;
                }
              }

              else
              {
                config.input.gamepad.scepad.led_color_r    = 0;
                config.input.gamepad.scepad.led_color_g    = 0;
                config.input.gamepad.scepad.led_color_b    = 0;
              }
              config.utility.save_async ();
            }

            if (bHasBluetooth)
            {
              ImGui::SetItemTooltip ("可以關閉 RGB 燈光以節省電力...");
            }

            ImGui::BeginGroup ();
            ImGui::BeginGroup ();
            if (bOverrideRGB)
            {
              //ImGui::SameLine ();

              if (iOrigRGBSel != 1)
                SK_ImGui_BeginDisabled ();

              float color [3] = { (float)config.input.gamepad.scepad.led_color_r / 255.0f,
                                  (float)config.input.gamepad.scepad.led_color_g / 255.0f,
                                  (float)config.input.gamepad.scepad.led_color_b / 255.0f };
              
              ImGui::SetColorEditOptions (ImGuiColorEditFlags_DisplayRGB     |
                                          ImGuiColorEditFlags_PickerHueWheel |
                                          ImGuiColorEditFlags_NoSidePreview  |
                                          ImGuiColorEditFlags_NoAlpha);

              if (ImGui::ColorEdit3 ("###PlayStation_RGB", color))
              {
                config.input.gamepad.scepad.led_color_r = (int)(roundf (color [0] * 255.0f));
                config.input.gamepad.scepad.led_color_g = (int)(roundf (color [1] * 255.0f));
                config.input.gamepad.scepad.led_color_b = (int)(roundf (color [2] * 255.0f));
                config.utility.save_async ();
              }

              ImGui::SameLine ();

              if (iOrigRGBSel != 1)
                SK_ImGui_EndDisabled ();

              int brightness = 3 - config.input.gamepad.scepad.led_brightness;

              const char* szLabel = brightness == 0 ? "非常暗" :
                                    brightness == 1 ? "暗"      :
                                    brightness == 2 ? "中"      :
                                                      "亮";

              if (ImGui::SliderInt ("LED 亮度###LED Brightness", &brightness, 0, 3, szLabel))
              {
                config.input.gamepad.scepad.led_brightness = 3 - brightness;
                config.utility.save_async ();
              }

              ImGui::SetItemTooltip ("控制狀態指示燈與 RGB 燈光的亮度");
            }
            else {
              ImGui::SameLine ();
            }
            ImGui::EndGroup ();

            ///if (bHasBluetooth && bHasSimpleBluetooth && (! bHasNonBluetooth))
            ///{
            ///  if (ImGui::BeginItemTooltip ())
            ///  {
            ///    ImGui::TextUnformatted ("Bluetooth Compatibility Mode is Active");
            ///    ImGui::Separator       ();
            ///    ImGui::BulletText      ("RGB Overrides may only apply after a game triggers rumble, or if you use USB.");
            ///    ImGui::BulletText      ("This avoids changing your Bluetooth controller from DualShock3 mode to DualShock4/DualSense in games that do not use DualShock4+ features.");
            ///    ImGui::EndTooltip      ();
            ///  }
            ///}

#if 0
            bool changed =
              ImGui::SliderInt ( "HID 輸入緩衝區###HID Input Buffers",
                &config.input.gamepad.hid.max_allowed_buffers, 2, 128, "%d 個緩衝區的環狀佇列" );

            if (ImGui::BeginItemTooltip ())
            {
              ImGui::TextUnformatted ("減少手把的輸入緩衝佇列 (延遲)");
              ImGui::Separator       ();
              ImGui::BulletText      (
                "適用於原生支援 DualSense/DualShock 4 的遊戲與 SK 的 XInput 模式");
              ImGui::BulletText      (
                "調低此值 (預設=32) 理論上可能造成輸入遺失");
              ImGui::BulletText      (
                "不影響 Steam Input 與 DS4Windows");
              ImGui::EndTooltip      ();
            }

            if (changed)
            {
              config.input.gamepad.hid.max_allowed_buffers =
                std::clamp (config.input.gamepad.hid.max_allowed_buffers, 2, 512);

              for ( auto& controller : SK_HID_PlayStationControllers )
              {
                if (controller.bConnected)
                {
                  controller.setBufferCount      (config.input.gamepad.hid.max_allowed_buffers);
                  controller.setPollingFrequency (0);
                }
              }

              for ( auto &[handle, hid_controller] : SK_HID_DeviceFiles )
              {
                if (hid_controller.hFile != INVALID_HANDLE_VALUE &&
                    hid_controller.hFile == handle) // Sanity Check
                {
                  hid_controller.setBufferCount      (config.input.gamepad.hid.max_allowed_buffers);
                  hid_controller.setPollingFrequency (0);
                }
              }

              config.utility.save_async ();
            }
#endif

            ImGui::EndGroup   ();
          }

          else
          {
            ImGui::SameLine   ();
            ImGui::BulletText ( ICON_FA_BLUETOOTH
              " 相容模式：不支援 DualShock 3 以後的新功能。"
            );

            if (ImGui::BeginItemTooltip ())
            {
              ImGui::TextUnformatted (
                "請插上手把線，或在遊戲中觸發震動，讓藍牙手把切換到 DualShock 4 / DualSense 模式；詳細說明請參考「相容性選項」。"
                ""
                ""
              );
#define SK_HID_BROKEN_DUALSHOCK4_REV2
#ifdef  SK_HID_BROKEN_DUALSHOCK4_REV2
                if (bHasDualShock4v2_Bt)
                {
                  ImGui::Separator   ();
                  ImGui::BulletText  (
                    "在相容模式下，DualShock 4 v2 手把無法透過藍牙搭配 SK 使用。"
                  );
                }
#endif
              ImGui::EndTooltip      ();
            }
          }

          if (bDualSense)
          {
            if (ImGui::Checkbox ("強化 DualSense 震動###Enhanced DualSense Rumble", &config.input.gamepad.dualsense.improved_rumble))
            {
              config.utility.save_async ();
            }

            ImGui::SetItemTooltip ("增加震動的動態範圍，但許多以標準動態範圍設計震動的遊戲會感覺震動變弱。"
                                   "");

            ImGui::SameLine ();

            if (! config.input.gamepad.dualsense.improved_rumble)
            {
              //float orig = config.input.gamepad.dualsense.rumble_strength;
              if ( ImGui::SliderFloat ( "震動馬達強度###Rumble Motor Power Level",
                                          &config.input.gamepad.dualsense.rumble_strength,
                                            12.5f, 100.0f, "%4.1f%%"))
              {
                config.utility.save_async ();
                //if (     config.input.gamepad.dualsense.rumble_strength > 93.75f && config.input.gamepad.dualsense.rumble_strength > orig)
                //         config.input.gamepad.dualsense.rumble_strength = 100.0f;
                //else if (config.input.gamepad.dualsense.rumble_strength > 12.5   && config.input.gamepad.dualsense.rumble_strength != 100.0f)
                //         config.input.gamepad.dualsense.rumble_strength -=
                //  fmodf (config.input.gamepad.dualsense.rumble_strength, 12.5f);

                for ( auto& ps_controller : SK_HID_PlayStationControllers )
                {
                  ps_controller.write_output_report ();
                }
              }

              if (ImGui::BeginItemTooltip ())
              {
                ImGui::TextUnformatted ("DualSense 手把沒有震動馬達，是由韌體用觸覺回饋 (haptics) 模擬震動...");
                ImGui::Separator       ();
                ImGui::BulletText      ("這是模擬的馬達強度，每段 12.5%%。");
                ImGui::EndTooltip      ();
              }
            }

            else
            {
              static float always_37 = 37.5f;

              ImGui::BeginDisabled ();
              ImGui::SliderFloat   ( "震動馬達強度###Rumble Motor Power Level",
                                       &always_37,
                                         12.5f, 100.0f, "%4.1f%%" );
              ImGui::EndDisabled   ();
            }                      
          }
          ImGui::TreePop  (  );
        }
        else
          config.input.gamepad.hid.calc_latency = false;

        if (bHasDualSenseEdge || bHasDualSense || bHasDualShock4v2 || bHasDualShock4 || bHasBluetooth)
        {
#if 0
          static HMODULE hModScePad =
            SK_GetModuleHandle (L"libscepad.dll");

          if (hModScePad)
          {
            ImGui::Checkbox ("Hook libScePad", &config.input.gamepad.hook_scepad);

            ImGui::SetItemTooltip ("SONY 的原生輸入 API；在使用它的遊戲中可解鎖更多設定");

            if (config.input.gamepad.hook_scepad && last_scepad != 0)
            {
              ImGui::SameLine   (0.0f, 30);

              ImGui::BeginGroup ();
              ImGui::Checkbox   ("停用觸控板###Disable Touchpad",             &config.input.gamepad.scepad.disable_touch);
              ImGui::Checkbox   ("用 Share 鍵當作觸控板點擊###Use Share as Touchpad Click",  &config.input.gamepad.scepad.share_clicks_touch);
              ImGui::EndGroup   ();

              ImGui::SameLine   ();
            }

            else
              ImGui::SameLine   (0.0f, 30);
          }
#endif

          static bool has_gameinput =
            GetModuleHandleW (L"GameInput.dll") != nullptr;

          if ((has_gameinput && SK_GameInput_Backend->reads [2] > 0) || (pNewestInput != nullptr && pNewestInput->_vibration.trigger.used))
          {
            ImGui::TreePush    (""); bool changed =
            ImGui::SliderFloat ("左扳機###Left Trigger", &config.input.gamepad.impulse_strength_l, 0.0f, 1.5f, "%3.1fx 扳機震動強度");
            ImGui::SameLine    ( ); changed |=
            ImGui::SliderFloat ("右扳機###Right Trigger", &config.input.gamepad.impulse_strength_r, 0.0f, 1.5f, "%3.1fx 扳機震動強度");
            ImGui::TreePop     ( );

            config.utility.save_async_if (changed);
          }

          ImGui::BeginGroup ();
          bool compat_expanded =
            ImGui::TreeNode ("相容性選項###Compatibility Options");

          if (compat_expanded)
          {
            bool hovered    = false;
            bool changed    = false;
            bool alt_models = false;

            ImGui::BeginGroup ();
            if (bHasDualSenseEdge)
            {
              alt_models = true;

              bool spoof =
                (config.input.gamepad.scepad.hide_ds_edge_pid == SK_Enabled);

              if (ImGui::Checkbox ("將 DualSense Edge 識別為 DualSense###Identify DualSense Edge as DualSense", &spoof))
              {
                changed = true;

                config.input.gamepad.scepad.hide_ds_edge_pid = spoof ? SK_Enabled
                                                                     : SK_Disabled;
              }

              hovered |= ImGui::IsItemHovered ();
            }

            if (bHasDualShock4v2)
            {
              alt_models = true;

              bool spoof =
                (config.input.gamepad.scepad.hide_ds4_v2_pid == SK_Enabled);

              if (ImGui::Checkbox ("將 DualShock 4 v2 識別為 DualShock 4###Identify DualShock 4 v2 as DualShock 4", &spoof))
              {
                changed = true;

                config.input.gamepad.scepad.hide_ds4_v2_pid = spoof ? SK_Enabled
                                                                    : SK_Disabled;
              }

              hovered |= ImGui::IsItemHovered ();
            }

            if (bHasDualShock4)
            {
              alt_models = true;

              bool spoof =
                (config.input.gamepad.scepad.show_ds4_v1_as_v2 == SK_Enabled);

              if (ImGui::Checkbox ("將 DualShock 4 識別為 DualShock 4 v2###Identify DualShock 4 as DualShock 4 v2", &spoof))
              {
                changed = true;

                config.input.gamepad.scepad.show_ds4_v1_as_v2 = spoof ? SK_Enabled
                                                                      : SK_Disabled;
              }

              hovered |= ImGui::IsItemHovered ();
            }

            if (hovered)
            {
              ImGui::BeginTooltip    ();
              ImGui::TextUnformatted ("識別為其他型號，可能有助於啟用遊戲對你手把的原生支援"
                                      "");
              ImGui::Separator       ();
              ImGui::BulletText      ("重新連接手把後生效");
              ImGui::EndTooltip      ();
            }
            ImGui::EndGroup ();

            if (bHasBluetooth)
            {
              if (alt_models) ImGui::SameLine ();

              ImGui::BeginGroup   ();
              if (ImGui::Checkbox ("目前遊戲需要 " ICON_FA_BLUETOOTH " 相容模式",
                   &config.input.gamepad.bt_input_only))
              { if (config.input.gamepad.bt_input_only)
                {
                  if ( SK_WinMM_Backend->reads [2] + 
                       SK_DI7_Backend->reads   [2] +
                       SK_DI8_Backend->reads   [2] > 0 )
                  {
                    SK_DeferCommand ("Input.Gamepad.PowerOff 1");
                  }
                }

                changed = true;
              }

              if (ImGui::BeginItemTooltip ())
              {
                ImGui::TextUnformatted
                                  ( "目前遊戲只支援 DirectInput 時請啟用"
                  ""
                                   );
                ImGui::Separator  ();
                ImGui::BulletText (
                  "如果偵測到遊戲嘗試使用 WinMM 或 DirectInput，SK 會關閉手把電源。"
                  "");
                ImGui::Separator  ();
                ImGui::TextUnformatted
                                  ( "重新開機後，手把會相容於 DirectInput (直到有程式使用震動或設定 LED 為止)。"
                  ""
                  "" );
                ImGui::EndTooltip ();
              }

              if (! config.input.gamepad.bt_input_only)
              {
                if (ImGui::Checkbox ( "藍牙連線時一律啟用完整功能 " ICON_FA_BLUETOOTH,
                                        &config.input.gamepad.scepad.enable_full_bluetooth))
                {
                  changed = true;
                }

                if (ImGui::BeginItemTooltip ())
                {
                  ImGui::TextUnformatted ("允許 SK 使用手把的完整功能，即使需要啟用進階藍牙模式。"
                                          "");
                  ImGui::Separator       ();
                  ImGui::BulletText      ("一般情況下 SK 會讓藍牙手把維持原本的模式，但這會讓 SK 部分功能無法使用。"
                                          "");
                  ImGui::BulletText      ("如果 SK 把藍牙手把切換到完整功能模式，部分 DirectInput 遊戲可能要等手把關機後才能正常運作。"
                                          ""
                                          "");
#define SK_HID_BROKEN_DUALSHOCK4_REV2
#ifdef  SK_HID_BROKEN_DUALSHOCK4_REV2
                  if (bHasDualShock4v2_Bt)
                  {
                    ImGui::Separator     ();
                    ImGui::BulletText    (
                      "必須啟用此選項，DualShock 4 v2 手把才能透過藍牙搭配 SK 使用"
                    );
                  }
                  else
                  {
                    ImGui::Separator     ();
                  }

                  ImGui::TextUnformatted ("這是全域設定。");
#endif
                  ImGui::EndTooltip      ();
                }
              }
              ImGui::EndGroup ();
            }

            config.utility.save_async_if (changed);

            ImGui::TreePop  (  );
          }
          ImGui::EndGroup   ();
          ImGui::SameLine   ();
          ImGui::BeginGroup ();
          if (ImGui::TreeNode ("按鍵對應###Button Mapping"))
          {
            ImGui::BeginGroup      ();
            ImGui::TextUnformatted ("觸控板:   ");
            if (bHasDualSenseEdge)
            {
              ImGui::TextUnformatted ("Fn 左:    ");
              ImGui::TextUnformatted ("Fn 右:   ");
              ImGui::TextUnformatted ("背鍵 左:  ");
              ImGui::TextUnformatted ("背鍵 右: ");
            }
            ImGui::EndGroup        ();
            ImGui::SameLine        ();
            ImGui::BeginGroup      ();
            bool               selected     = false;
            static std::string mapping_name = "";
            static UINT        mapping_idx  = 0;
            if (ImGui::Selectable (SK_FormatString ("%ws###Touchpad_Binding",    SK_HID_GetGamepadButtonBinding (13)->c_str ()).c_str (), &selected, ImGuiSelectableFlags_DontClosePopups))
            {
              mapping_idx  = 13;
              mapping_name = "觸控板點擊";
            }
            if (bHasDualSenseEdge)
            {
              if (ImGui::Selectable (SK_FormatString ("%ws###FnLeft_Binding",    SK_HID_GetGamepadButtonBinding (15)->c_str ()).c_str (), &selected, ImGuiSelectableFlags_DontClosePopups))
              {
                mapping_idx  = 15;
                mapping_name = "Fn 左";
              }
              if (ImGui::Selectable (SK_FormatString ("%ws###FnRight_Binding",   SK_HID_GetGamepadButtonBinding (16)->c_str ()).c_str (), &selected, ImGuiSelectableFlags_DontClosePopups))
              {
                mapping_idx  = 16;
                mapping_name = "Fn 右";
              }
              if (ImGui::Selectable (SK_FormatString ("%ws###BackLeft_Binding",  SK_HID_GetGamepadButtonBinding (17)->c_str ()).c_str (), &selected, ImGuiSelectableFlags_DontClosePopups))
              {
                mapping_idx  = 17;
                mapping_name = "背鍵 左";
              }
              if (ImGui::Selectable (SK_FormatString ("%ws###BackRight_Binding", SK_HID_GetGamepadButtonBinding (18)->c_str ()).c_str (), &selected, ImGuiSelectableFlags_DontClosePopups))
              {
                mapping_idx  = 18;
                mapping_name = "背鍵 右";
              }
            }
            ImGui::EndGroup        ();
            ImGui::TreePop         ();
            if (mapping_idx != 0)
            {
              if (! ImGui::IsPopupOpen ("PlayStationButtonBinding_v1"))
                    ImGui::OpenPopup   ("PlayStationButtonBinding_v1");
            }
            if (ImGui::BeginPopup ("PlayStationButtonBinding_v1"))
            {
              ImGui::Text (
                "請按下要對應到「%hs」的按鍵。",
                  mapping_name.c_str ()
              );

              ImGui::Separator ();

              if (ImGui::Button ("取消###Cancel"))
              {
                mapping_idx = 0;

                ImGui::CloseCurrentPopup ();
              }

              else
              {
                ImGui::SameLine ();

                if (ImGui::Button ("清除###Clear"))
                {
                  SK_HID_AssignGamepadButtonBinding (
                            mapping_idx, nullptr, 0 );

                  mapping_idx = 0;

                  ImGui::CloseCurrentPopup ();
                }

                else
                {
                  for ( UINT idx = 8; idx < 255 ; ++idx )
                  {
                    if (ImGui::IsKeyPressed (ImGui_ImplWin32_VirtualKeyToImGuiKey (idx)))
                    {
                      SK_HID_AssignGamepadButtonBinding (
                        mapping_idx,
                          virtKeyCodeToHumanKeyName [(BYTE)idx],
                                                           idx);

                      mapping_idx = 0;

                      ImGui::CloseCurrentPopup ();
                      break;
                    }
                  }
                }
              }

              ImGui::EndPopup ();
            }
          }
          ImGui::EndGroup ();
        }

        ImGui::PopStyleColor (3);
      }
// TODO
#if 0
      ImGui::Separator ();

extern float SK_ImGui_PulseTitle_Duration;
extern float SK_ImGui_PulseTitle_Strength;

extern float SK_ImGui_PulseButton_Duration;
extern float SK_ImGui_PulseButton_Strength;

extern float SK_ImGui_PulseNav_Duration;
extern float SK_ImGui_PulseNav_Strength;

      ImGui::SliderFloat ("NavPulseStrength", &SK_ImGui_PulseNav_Strength, 0.0f, 2.0f);
      ImGui::SliderFloat ("NavPulseDuration", &SK_ImGui_PulseNav_Duration, 0.0f, 1000.0f);

      ImGui::SliderFloat ("ButtonPulseStrength", &SK_ImGui_PulseButton_Strength, 0.0f, 2.0f);
      ImGui::SliderFloat ("ButtonPulseDuration", &SK_ImGui_PulseButton_Duration, 0.0f, 1000.0f);

      ImGui::SliderFloat ("TitlePulseStrength", &SK_ImGui_PulseTitle_Strength, 0.0f, 2.0f);
      ImGui::SliderFloat ("TitlePulseDuration", &SK_ImGui_PulseTitle_Duration, 0.0f, 1000.0f);
#endif

      static LARGE_INTEGER
        liLastPoll [16] = { { }, { }, { }, { }, { }, { }, { }, { },
                            { }, { }, { }, { }, { }, { }, { }, { } };
      static UINT
        uiLastErr  [16] = { JOYERR_NOERROR, JOYERR_NOERROR, JOYERR_NOERROR, JOYERR_NOERROR,
                            JOYERR_NOERROR, JOYERR_NOERROR, JOYERR_NOERROR, JOYERR_NOERROR,
                            JOYERR_NOERROR, JOYERR_NOERROR, JOYERR_NOERROR, JOYERR_NOERROR,
                            JOYERR_NOERROR, JOYERR_NOERROR, JOYERR_NOERROR, JOYERR_NOERROR };

      auto GamepadDebug = [&](UINT idx) ->
      void
      {
        //// Only 2 joysticks (possibly fewer if the driver's b0rked)
        //if ( idx >= SK_joyGetNumDevs () )
        //{
        //  return;
        //}

        // Throttle polling on errors => once every 750 ms
        //
        //   Proper solution involves watching for a device notification,
        //     but I don't want to bother with that right now :)
        if (                  uiLastErr [idx] != JOYERR_NOERROR &&
             SK_DeltaPerfMS (liLastPoll [idx].QuadPart, 1) < ( idx == 0 ?  6666.6 :
                                                                          12121.2 ) )
        {
          return;
        }

        JOYINFOEX joy_ex   { };
        JOYCAPSW  joy_caps { };

        joy_ex.dwSize  = sizeof (JOYINFOEX);
        joy_ex.dwFlags = JOY_RETURNALL      | JOY_RETURNPOVCTS |
                         JOY_RETURNCENTERED | JOY_USEDEADZONE;

        uiLastErr        [idx] =
       SK_joyGetDevCapsW (idx, &joy_caps, sizeof (JOYCAPSW));
              liLastPoll [idx] = SK_QueryPerf ();
        if (   uiLastErr [idx] != JOYERR_NOERROR || joy_caps.wCaps == 0)
        {
          if (joy_caps.wCaps == 0)
            uiLastErr [idx] = JOYERR_NOCANDO;

          return;
        }

        uiLastErr     [idx] =
       SK_joyGetPosEx (idx, &joy_ex);
           liLastPoll [idx] = SK_QueryPerf ();
        if (uiLastErr [idx] != JOYERR_NOERROR)
          return;

        ImGui::PushID (idx);

        std::stringstream buttons;

        const unsigned int max_buttons =
          std::min (16U, joy_caps.wMaxButtons);

        for ( unsigned int i = 0,
                           j = 0           ;
                           i < max_buttons ;
                         ++i )
        {
          if (joy_ex.dwButtons & (1 << i))
          {
            if (j != 0)
              buttons << ", ";

            buttons << "Button " << std::to_string (i);

            ++j;
          }
        }

        ImGui::PushStyleColor (ImGuiCol_Header,        ImVec4 (0.90f, 0.40f, 0.40f, 0.45f));
        ImGui::PushStyleColor (ImGuiCol_HeaderHovered, ImVec4 (0.90f, 0.45f, 0.45f, 0.80f));
        ImGui::PushStyleColor (ImGuiCol_HeaderActive,  ImVec4 (0.87f, 0.53f, 0.53f, 0.80f));

        bool expanded = ImGui::CollapsingHeader (SK_FormatString ("%ws##JOYSTICK_DEBUG", joy_caps.szPname).c_str ());

        ////ImGui::Combo          ("Gamepad Type", &config.input.gamepad.predefined_layout, "PlayStation 4\0Steam\0\0", 2);
        ////ImGui::SetItemTooltip ("This setting is only used if XInput or DirectInput are not working.");
        ////ImGui::SameLine       ();
        ////ImGui::Checkbox       ("Use DirectInput instead of XInput", &config.input.gamepad.native_ps4);

        if (expanded)
        {
          ImGui::TreePush        (       ""       );

          ImGui::TextUnformatted (buttons.str ().c_str ());

          const float angle =
            static_cast <float> (joy_ex.dwPOV) / 100.0f;

          if (joy_ex.dwPOV != JOY_POVCENTERED)
            ImGui::Text ((const char *)u8" D-Pad:  %4.1f°", angle);
          else
            ImGui::Text (                " D-Pad:  Centered");

          struct axis_s {
            const char* label;
            float       min, max;
            float       now;
          }
            const axes [6] = { { "X-Axis", static_cast <float> (joy_caps.wXmin),
                                           static_cast <float> (joy_caps.wXmax),
                                           static_cast <float> (joy_ex.dwXpos) },

                               { "Y-Axis", static_cast <float> (joy_caps.wYmin),
                                           static_cast <float> (joy_caps.wYmax),
                                           static_cast <float> (joy_ex.dwYpos) },

                               { "Z-Axis", static_cast <float> (joy_caps.wZmin),
                                           static_cast <float> (joy_caps.wZmax),
                                           static_cast <float> (joy_ex.dwZpos) },

                               { "R-Axis", static_cast <float> (joy_caps.wRmin),
                                           static_cast <float> (joy_caps.wRmax),
                                           static_cast <float> (joy_ex.dwRpos) },

                               { "U-Axis", static_cast <float> (joy_caps.wUmin),
                                           static_cast <float> (joy_caps.wUmax),
                                           static_cast <float> (joy_ex.dwUpos) },

                               { "V-Axis", static_cast <float> (joy_caps.wVmin),
                                           static_cast <float> (joy_caps.wVmax),
                                           static_cast <float> (joy_ex.dwVpos) } };

          const UINT max_axes =
            std::min (6U, joy_caps.wMaxAxes);

          for ( UINT axis = 0         ;
                     axis <  max_axes ;
                   ++axis )
          {
            auto  const range  = static_cast <float>  (axes [axis].max - axes [axis].min);
            float const center = static_cast <float> ((axes [axis].max + axes [axis].min)) / 2.0f;
            float       rpos   = 0.5f;

            if (static_cast <float> (axes [axis].now) < center)
              rpos = center - (center - axes [axis].now);
            else
              rpos = static_cast <float> (axes [axis].now - axes [axis].min);

            ImGui::ProgressBar ( rpos / range,
                                   ImVec2 (-1.0f, 0.0f),
                                     SK_FormatString ( "%s [ %.0f, { %.0f, %.0f } ]",
                                                         axes [axis].label, axes [axis].now,
                                                         axes [axis].min,   axes [axis].max ).c_str () );
          }

          ImGui::TreePop     ( );
        }
        ImGui::PopStyleColor (3);
        ImGui::PopID         ( );
      };

      if (show_debug_option)
      {
        static DWORD dwLastCheck = current_time;
        static UINT  dwLastCount = SK_joyGetNumDevs ();

        const DWORD _CHECK_INTERVAL = 1500UL;

        UINT count =
          ( dwLastCheck < (current_tick - _CHECK_INTERVAL) ) ?
                    SK_joyGetNumDevs () : dwLastCount;

        if (dwLastCheck < (current_tick - _CHECK_INTERVAL))
            dwLastCount = count;

        if (  count > 0) { GamepadDebug (JOYSTICKID1);
          if (count > 1) {
            for ( UINT i = 1 ; i < count ; ++i )
              GamepadDebug (i);
          }
        }
      }

      if (config.input.gamepad.hook_xinput && SK_ImGui_HasXboxController ())
      {
        static bool   started    = false;
        static HANDLE hStartStop =
          SK_CreateEvent (nullptr, TRUE, FALSE, nullptr);

        static double high_min = std::numeric_limits <double>::max (),
                      high_max,
                      avg;

        static double high_min_f = std::numeric_limits <double>::max (),
                      high_max_f,
                      avg_f;

        if (ImGui::Button (started ? "停止 XInput 輪詢測試###Stop XInput Polling Test" :
                                     "開始 XInput 輪詢測試"))
        {
          if (! started) { avg     =  0.0; gamepad_stats->reset ();
                           avg_f   =  0.0;
                           started = true;  SetEvent   (hStartStop); }
          else           { started = false; ResetEvent (hStartStop); }

          SK_RunOnce (
            SK_Thread_CreateEx ([](LPVOID) -> DWORD
            {
              XINPUT_STATE states [2] = { };
              ULONGLONG    times  [2] = { };
              ULONGLONG    times_ [2] = { };
              int                  i  =  0;

              do
              {
                SK_WaitForSingleObject (hStartStop, INFINITE);

                if (SK_XInput_PollController (static_cast <INT> (config.input.gamepad.xinput.ui_slot), &states [i % 2]))
                {
                  XINPUT_STATE& old = states [(i + 1) % 2];
                  XINPUT_STATE& now = states [ i++    % 2];

                  if (old.dwPacketNumber < now.dwPacketNumber)
                  {
                    LARGE_INTEGER nowTime = SK_QueryPerf ();

                    // Validation:  Only counts samples where the gamepad state changed
                    if (0 != memcmp (&old.Gamepad, &now.Gamepad, sizeof (XINPUT_GAMEPAD)))
                    {
                      ULONGLONG oldTime = times_ [0];
                                          times_ [0] = times_ [1];
                                          times_ [1] = nowTime.QuadPart;

                      gamepad_stats_filtered->addSample ( 1000.0 *
                        static_cast <double> (times_ [0] - oldTime) /
                        static_cast <double> (SK_PerfFreq),
                          nowTime
                      );
                    }

                    // Raw Sample Times (whether valid or not)
                    ULONGLONG oldTime = times [0];
                                        times [0] = times [1];
                                        times [1] = nowTime.QuadPart;

                    gamepad_stats->addSample ( 1000.0 *
                      static_cast <double> (times [0] - oldTime) /
                      static_cast <double> (SK_PerfFreq),
                        nowTime
                    );
                  }
                }
              } while (0 == ReadAcquire (&__SK_DLL_Ending));

              SK_Thread_CloseSelf ();

              return 0;
            }, L"[SK] XInput Polling Tester", (LPVOID)hStartStop);
          );
        }

        if (ImGui::BeginItemTooltip ())
        {
          ImGui::TextUnformatted ("測試 XInput 模擬軟體 (例如 DSX 或 Steam Input) 與 Xbox 硬體的資料回報率。");
          ImGui::Separator       ();
          ImGui::BulletText      ("在 2.5 秒內測量裝置 / 傳輸 / 驅動程式回報率的穩定度。");
          ImGui::BulletText      ("驗證 XUSB 驅動程式只在感測器讀值改變時才產生封包序列。");
          ImGui::Separator       ();
          ImGui::TextUnformatted ("如果驗證後的數值差很多，代表有 HID 過濾器在灌水 (假超頻)。");
          ImGui::EndTooltip      ();
        }

        ImGui::SameLine    ( );
        ImGui::BeginGroup  ( );

        if (started)
        {
          ImGui::BeginGroup( );
          ImGui::Text      ( "%i 個原始樣本",                gamepad_stats->calcNumSamples (2.5) );
          ImGui::Text      ( "%i 個驗證後樣本", gamepad_stats_filtered->calcNumSamples (2.5) );
          ImGui::EndGroup  ( );
          ImGui::SameLine  ( );
          ImGui::BeginGroup( );
          ImGui::Text      ( "最小, 最大:\t%3.1f Hz, %3.1f Hz", 1000.0 /          gamepad_stats->calcMax (2.5),
                                                              1000.0 /          gamepad_stats->calcMin (2.5) );
          ImGui::Text      ( "最小, 最大:\t%3.1f Hz, %3.1f Hz", 1000.0 / gamepad_stats_filtered->calcMax (2.5),
                                                              1000.0 / gamepad_stats_filtered->calcMin (2.5) );
          ImGui::EndGroup  ( );
          ImGui::SameLine  ( );
          ImGui::BeginGroup( );
          ImGui::Text      ( "   %4.2f Hz", 1000.0 / gamepad_stats->calcMean          (2.5) );
          ImGui::Text      ( "   %4.2f Hz", 1000.0 / gamepad_stats_filtered->calcMean (2.5) );
          ImGui::EndGroup  ( );

          avg_f = (gamepad_stats_filtered->calcMean (2.5) + avg_f) / 2.0f;
          avg   = (gamepad_stats->calcMean          (2.5) + avg  ) / 2.0f;
        }

        else if (avg > 0.0f && avg_f > 0.0f)
        {
          ImGui::BeginGroup( );
          if (avg   < 250.0)
            ImGui::Text    ( "平均資料速率:");
          if (avg_f < 250.0)
            ImGui::Text    ( "驗證後資料速率:");
          ImGui::EndGroup  ( );
          ImGui::SameLine  ( );
          ImGui::BeginGroup( );
          if (avg   < 250.0)
            ImGui::Text    ( "%4.2f Hz", 1000.0f / avg   );
          if (avg_f < 250.0)
            ImGui::Text    ( "%4.2f Hz", 1000.0f / avg_f );
          ImGui::EndGroup  ( );
        }
        ImGui::EndGroup    ( );
      }
      ImGui::TreePop       ( );
    }

    const bool devices =
      ImGui::CollapsingHeader ("啟用 / 停用裝置###Enable / Disable Devices", ImGuiTreeNodeFlags_DefaultOpen);

    if (devices)
    {
      ImGui::TreePush     ("");
      ImGui::BeginGroup   (  );
      ImGui::BeginGroup   (  );
      bool mouse_changed =
      ImGui::Combo        ("滑鼠輸入###Mouse Input", &config.input.mouse.org_disabled_to_game,
                           "啟用\0停用 (一律)\0停用 (在背景時)\0\0");
      bool keyboard_changed =
      ImGui::Combo        ("鍵盤輸入###Keyboard Input", &config.input.keyboard.org_disabled_to_game,
                           "啟用\0停用 (一律)\0停用 (在背景時)\0\0");

      if (mouse_changed)   config.input.mouse.       disabled_to_game =
                           config.input.mouse.   org_disabled_to_game;
      if (keyboard_changed)config.input.keyboard.    disabled_to_game =
                           config.input.keyboard.org_disabled_to_game;

      config.utility.save_async_if (mouse_changed || keyboard_changed);

      if (config.input.keyboard.disabled_to_game == SK_InputEnablement::DisabledInBackground)
        ImGui::SetItemTooltip ("大部分遊戲本來就會在背景時阻擋鍵盤輸入...");

      if (/*config.input.gamepad.hook_dinput7        ||*/ config.input.gamepad.hook_dinput8   ||
            config.input.gamepad.hook_hid            ||   config.input.gamepad.hook_xinput    ||
            config.steam.appid != 0                  ||   config.input.gamepad.hook_raw_input ||
            config.input.gamepad.hook_windows_gaming ||   config.input.gamepad.hook_winmm )
      {
        bool changed =
          ImGui::Combo ("手把輸入###Gamepad Input", &config.input.gamepad.disabled_to_game,
                        "啟用\0停用 (一律)\0停用 (在背景時)\0\0");

        if (changed)
        {
          SK_Steam_ProcessWindowActivation (game_window.active);
        }
      }
      ImGui::EndGroup     (  );
      ImGui::SameLine     (  );
      ImGui::SeparatorEx  (ImGuiSeparatorFlags_Vertical);
      ImGui::SameLine     (  );
      ImGui::BeginGroup   (  );
      ImGui::PushStyleColor
                          (ImGuiCol_Text, ImVec4 (0.75f, 0.75f, 0.75f, 1.f));
      ImGui::PushItemWidth(
        ImGui::GetFont ()->CalcTextSizeA (
          1.0f, FLT_MAX, 0.0f, "If \"Continue Rendering\" and Gamepad Input are Enabled, TTT"
        ).x
      );
      ImGui::TextWrapped  ("如果啟用了「繼續渲染」與手把輸入，就能在其他應用程式使用鍵盤滑鼠的同時，繼續用手把玩這款遊戲。"
                           ""
                           "");
      ImGui::PopItemWidth (  );
      ImGui::PopStyleColor(  );
      ImGui::EndGroup     (  );
      ImGui::Separator    (  );
      ImGui::EndGroup     (  );
      ImGui::BeginGroup   (  );
      ImGui::TextColored  (ImVec4 (.666f, 1.f, 1.f, 1.f), ICON_FA_INFO_CIRCLE);
      ImGui::SameLine     (  );
      ImGui::PushStyleColor
                          (ImGuiCol_Text, ImVec4 (0.825f, 0.825f, 0.825f, 1.f));
      ImGui::TextUnformatted
                          ("這些設定最好搭配「繼續渲染」一起使用 (請參考「視窗管理」)"
                           "");
      ImGui::PopStyleColor(  );
      ImGui::EndGroup     (  );
#if 0
      ImGui::Separator ();

      static std::vector <RAWINPUTDEVICE> keyboards_ = SK_RawInput_GetKeyboards ();

      if (! keyboards_.empty ())
      {
        static bool toggle =
          config.input.keyboard.disabled_to_game;

        if (toggle != config.input.keyboard.disabled_to_game)
        {
          toggle =
            config.input.keyboard.disabled_to_game;

          if (! toggle)
          {
            SK_RegisterRawInputDevices (&keyboards_ [0], 1, sizeof RAWINPUTDEVICE);
          }

          else
          {
            RAWINPUTDEVICE alt_x =
              keyboards_ [0];

            alt_x.usUsage     = HID_USAGE_GENERIC_KEYBOARD;
            alt_x.usUsagePage = HID_USAGE_PAGE_GENERIC;
            alt_x.dwFlags     = RIDEV_NOLEGACY | /*RIDEV_INPUTSINK |*/ RIDEV_NOHOTKEYS;

            SK_RegisterRawInputDevices (&alt_x, 1, sizeof RAWINPUTDEVICE);
          }
        }
      }

      auto _EnumDeviceFlags =
        [](            RAWINPUTDEVICE& device,
            std::vector <std::string>& flags,
            std::vector <std::string>& descs  ) ->
        void
        {
          const DWORD& dwFlags =
                device.dwFlags;

          if (dwFlags & RIDEV_REMOVE)
          {
            flags.emplace_back ("RIDEV_REMOVE");
            descs.emplace_back ("Ignoring Device Class");
          }
          if (dwFlags & RIDEV_EXCLUDE)
          {
            flags.emplace_back ("RIDEV_EXCLUDE");
            descs.emplace_back ("");
          }
          if (dwFlags & RIDEV_PAGEONLY)
          {
            flags.emplace_back ("RIDEV_PAGEONLY");
            descs.emplace_back ("");
          }
          if (dwFlags & RIDEV_NOLEGACY)
          {
            flags.emplace_back ("RIDEV_NOLEGACY");
            descs.emplace_back ("Disabling Win32 Device Messages");
          }
          if (dwFlags & RIDEV_INPUTSINK)
          {
            flags.emplace_back ("RIDEV_INPUTSINK");
            descs.emplace_back ("RawInput Delivers Data to non-Foreground Windows");
          }
          if (dwFlags & RIDEV_CAPTUREMOUSE)
          {
            flags.emplace_back ("RIDEV_CAPTUREMOUSE");
            descs.emplace_back ("Click-to-Activate Disabled");
          }
          if (dwFlags & RIDEV_NOHOTKEYS)
          {
            flags.emplace_back ("RIDEV_NOHOTKEYS");
            descs.emplace_back ("Ignoring Most System-defined Alt+... Hotkeys");
          }
          if (dwFlags & RIDEV_APPKEYS)
          {
            flags.emplace_back ("RIDEV_APPKEYS");
            descs.emplace_back ("Application-key Shortcuts are Enabled");
          }
          if (dwFlags & RIDEV_EXINPUTSINK)
          {
            flags.emplace_back ("RIDEV_EXINPUTSINK");
            descs.emplace_back ("Receive RawInput Data if Foreground App is Not using RawInput");
          }
          if (dwFlags & RIDEV_DEVNOTIFY)
          {
            flags.emplace_back ("RIDEV_DEVNOTIFY");
            descs.emplace_back ("Receive RawInput Data if Foreground App is Not using RawInput");
          }
        

      std::vector <RAWINPUTDEVICE> mice      = SK_RawInput_GetMice      ();
      std::vector <RAWINPUTDEVICE> keyboards = SK_RawInput_GetKeyboards ();

      std::vector <std::vector <std::string>> mouse_flags;
                                              mouse_flags.reserve (mice.size ());
      std::vector <std::vector <std::string>> mouse_descs;
                                              mouse_descs.reserve (mice.size ());
      std::vector <std::vector <std::string>> keyboard_flags;
                                              keyboard_flags.reserve (keyboards.size ());
      std::vector <std::vector <std::string>> keyboard_descs;
                                              keyboard_descs.reserve (keyboards.size ());

      ImGui::Text     ("Raw Input Setup");
      ImGui::TreePush ("");

      ImGui::BeginGroup (           );
      if (mice.size ())
      {
        ImGui::Text       ("Mice"     );
        ImGui::Separator  (           );

        int idx = 0;
        for (          auto mouse  : mice )                {
          _EnumDeviceFlags ( mouse, mouse_flags [  idx],
                                    mouse_descs [idx++] ); }

        ImGui::BeginGroup   ();
        for (  auto flag_array    : mouse_flags )
        { for (auto flag          : flag_array  )
          { ImGui::TextUnformatted (flag.c_str ());
        } } ImGui::EndGroup ();
        ImGui::SameLine     ();
        ImGui::BeginGroup   ();
        for (  auto desc_array    : mouse_descs )
        { for (auto desc          : desc_array  )
          { ImGui::TextUnformatted (desc.c_str ());
        } } ImGui::EndGroup ();
        ImGui::EndGroup     (                    );
      }

      if (keyboards.size ())
      {
        ImGui::SameLine     (                    );
        ImGui::BeginGroup   (                    );
        ImGui::Text         ("Keyboards"         );
        ImGui::Separator    (                    );

        int idx = 0;
        for (          auto  keyboard : keyboards )               {
          _EnumDeviceFlags ( keyboard,  keyboard_flags [  idx],
                                        keyboard_descs [idx++] ); }

        ImGui::BeginGroup     ();
        for (  auto flag_array  :   keyboard_flags )
        { for (auto flag        :   flag_array     )
          { ImGui::TextUnformatted (flag.c_str ());
        } } ImGui::EndGroup   ();
        ImGui::SameLine       ();
        ImGui::BeginGroup     ();
        for (  auto desc_array  : keyboard_descs )
        { for (auto desc        : desc_array     )
          { ImGui::TextUnformatted (desc.c_str ());
        } } ImGui::EndGroup   ();
      }
      ImGui::EndGroup ();
#endif
      ImGui::TreePop  ();
    }

    ImGui::TreePop       ( );
    ImGui::PopStyleColor (3);

    return true;
  }

  return false;
}


bool
SK_ImGui_KeybindSelect (SK_Keybind* keybind, const char* szLabel)
{
  std::ignore = keybind;

  bool ret = false;

  ImGui::PushStyleColor (ImGuiCol_Text, ImVec4 (0.667f, 0.667f, 0.667f, 1.0f));
  ImGui::PushItemWidth  (ImGui::GetContentRegionAvail ().x);

  ret =
    ImGui::Selectable (szLabel, false);

  ImGui::PopItemWidth  ();
  ImGui::PopStyleColor ();

  return ret;
}

volatile ULONG64 SK_ImGui_LastKeybindEditorFrame = 0;

void
SK_ImGui_BeginKeybindEditorFrame (void)
{
  WriteULong64Release (&SK_ImGui_LastKeybindEditorFrame, SK_GetFramesDrawn ());
}

ULONG64
SK_ImGui_GetLastKeybindEditorFrame (void)
{
  return
    ReadULong64Acquire (&SK_ImGui_LastKeybindEditorFrame);
}

SK_API
void
__stdcall
SK_ImGui_KeybindDialog (SK_Keybind* keybind)
{
  if (! keybind)
    return;

  auto& io =
    ImGui::GetIO ();

  const  float font_size = ImGui::GetFont ()->FontSize * io.FontGlobalScale;

  ImGui::SetNextWindowSizeConstraints ( ImVec2   (font_size *  9.0f, font_size * 3.0f),
                                          ImVec2 (font_size * 30.0f, font_size * 6.0f) );

  if (ImGui::BeginPopupModal (keybind->bind_name, nullptr, ImGuiWindowFlags_AlwaysAutoResize |
                                                           ImGuiWindowFlags_NoCollapse       | ImGuiWindowFlags_NoSavedSettings))
  {
    SK_ImGui_LastKeybindEditorFrame = SK_GetFramesDrawn ();

    io.WantCaptureKeyboard = true;

    int i = 0;

    for (i = 0x08; i < 256; i++)
    {
      if ( i == VK_LCONTROL || i == VK_RCONTROL || i == VK_CONTROL ||
           i == VK_LSHIFT   || i == VK_RSHIFT   || i == VK_SHIFT   ||
           i == VK_LMENU    || i == VK_RMENU    || i == VK_MENU )
        continue;

      // This key is normally hidden by ImGui and wouldn't work in the
      //   keybind editor...
      if (i == VK_TAB && (SK_GetAsyncKeyState (VK_TAB) & 0x8000) != 0)
        break;

      if (ImGui::IsKeyPressed (ImGui_ImplWin32_VirtualKeyToImGuiKey (i), false))
        break;
    }

    bool bEscape =
      ImGui::IsKeyPressed (ImGuiKey_Escape, false);

    if (i != 256)
    {
      ImGui::CloseCurrentPopup ();

      keybind->vKey = bEscape ? 0 :
           static_cast <SHORT> (i);
    }

    keybind->ctrl  = bEscape ? false : io.KeyCtrl;
    keybind->shift = bEscape ? false : io.KeyShift;
    keybind->alt   = bEscape ? false : io.KeyAlt;

    keybind->update ();

    ImGui::TextColored (ImVec4 (0.6f, 0.6f, 0.6f,1.f),
                        "按 ESC 清除快速鍵");
    ImGui::Separator   (                            );

    ImGui::Text        ("快速鍵:  %hs", SK_WideCharToUTF8 (keybind->human_readable).c_str ());

    ImGui::EndPopup ();
  }
}

struct SK_GamepadCombo_V0 {
  const wchar_t** button_names     = nullptr;
  std::string     combo_name       =  "";
  std::wstring    unparsed         = L"";
  int             buttons          = 0;
};

bool SK_ImGui_GamepadComboDialogActive = false;

SK_API
INT
__stdcall
SK_ImGui_GamepadComboDialog0 (SK_GamepadCombo_V0* combo)
{
  if (! combo)
    return 0;

  auto& io =
    ImGui::GetIO ();

  const  float font_size = ImGui::GetFont ()->FontSize * io.FontGlobalScale;

  ImGui::SetNextWindowSizeConstraints ( ImVec2 (font_size *  9, font_size * 3 ),
                                        ImVec2 (font_size * 30, font_size * 6));

  if ( ImGui::BeginPopupModal (
        combo->combo_name.c_str (), nullptr,
         ImGuiWindowFlags_AlwaysAutoResize |
         ImGuiWindowFlags_NoCollapse       | ImGuiWindowFlags_NoSavedSettings
       )
     )
  {
    SK_ImGui_GamepadComboDialogActive = true;
    nav_usable                        = false;
    io.NavVisible                     = false;
    io.NavActive                      = false;

    io.WantCaptureKeyboard = true;

    static WORD                last_buttons     = 0;
    static DWORD               last_change      = 0;
    static BYTE                last_trigger_l   = 0;
    static BYTE                last_trigger_r   = 0;
    static SK_GamepadCombo_V0* last_combo       = nullptr;
           XINPUT_STATE        state            = { };
    static std::wstring        unparsed;

    if (SK_XInput_PollController (0, &state))
    {
      if (last_combo != combo)
      {
        unparsed.clear ();
        last_combo     = combo;
        last_change    = 0;
        last_buttons   = state.Gamepad.wButtons;
        last_trigger_l = state.Gamepad.bLeftTrigger;
        last_trigger_r = state.Gamepad.bRightTrigger;
      }

      if ( last_buttons != state.Gamepad.wButtons || ( ( state.Gamepad.bLeftTrigger  > XINPUT_GAMEPAD_TRIGGER_THRESHOLD && last_trigger_l < XINPUT_GAMEPAD_TRIGGER_THRESHOLD ) ||
                                                       ( state.Gamepad.bLeftTrigger  < XINPUT_GAMEPAD_TRIGGER_THRESHOLD && last_trigger_l > XINPUT_GAMEPAD_TRIGGER_THRESHOLD ) )  ||
                                                     ( ( state.Gamepad.bRightTrigger > XINPUT_GAMEPAD_TRIGGER_THRESHOLD && last_trigger_r < XINPUT_GAMEPAD_TRIGGER_THRESHOLD ) ||
                                                       ( state.Gamepad.bRightTrigger < XINPUT_GAMEPAD_TRIGGER_THRESHOLD && last_trigger_r > XINPUT_GAMEPAD_TRIGGER_THRESHOLD ) ) )
      {
        last_trigger_l = state.Gamepad.bLeftTrigger;
        last_trigger_r = state.Gamepad.bRightTrigger;

        std::queue <const wchar_t*> buttons;

        if (state.Gamepad.bLeftTrigger  > XINPUT_GAMEPAD_TRIGGER_THRESHOLD)
          buttons.push (combo->button_names [16]);

        if (state.Gamepad.bRightTrigger > XINPUT_GAMEPAD_TRIGGER_THRESHOLD)
          buttons.push (combo->button_names [17]);

        for (int i = 0; i < 16; i++)
        {
          if (state.Gamepad.wButtons & ( 1 << i ))
          {
            buttons.push (combo->button_names [i]);
          }
        }

        unparsed.clear ();

        while (! buttons.empty ())
        {
          unparsed.append (buttons.front ());
                           buttons.pop   ();

          if (! buttons.empty ())
            unparsed.append (L"+");
        }

        last_buttons = state.Gamepad.wButtons;
        last_change  = SK::ControlPanel::current_time;
      }

      else if ( last_change >  0 &&
                last_change < (SK::ControlPanel::current_time - 1000UL) )
      {
        combo->unparsed = unparsed;

        for (int i = 0; i < 16; i++)
        {
          io.NavInputs [i] = 0.1f;
        }

        SK_ImGui_GamepadComboDialogActive = false;
        nav_usable                        = true;
        io.NavVisible                     = true;
        io.NavActive                      = true;
        last_combo                        = nullptr;
        ImGui::CloseCurrentPopup ();
        ImGui::EndPopup          ();
        return 1;
      }
    }

    if (io.KeysDown [VK_ESCAPE])
    {
      last_combo                          = nullptr;
      ImGui::CloseCurrentPopup ();
      ImGui::EndPopup          ();
      return -1;
    }

    ImGui::Text ("快速鍵:  %hs", SK_WideCharToUTF8 (unparsed).c_str ());

    ImGui::EndPopup ();
  }

  return 0;
}

void
SK_ImGui_CursorBoundaryConfig (bool window_mgmt = false)
{
  ImGui::BeginGroup     (  );
  if (! window_mgmt)
  {
    const bool allow_show_cursor = config.input.ui.allow_show_cursor;

    ImGui::BeginGroup   (  );
    ImGui::SameLine     (  );
    ImGui::BeginGroup   (  );
    ImGui::Checkbox     ("開啟介面時游標置中###Center Cursor on UI", &config.input.ui.center_cursor);
    ImGui::SetItemTooltip
                        ("開啟 SK 控制面板時，把系統游標移到面板中央。");
    ImGui::SameLine     (0.0f, 15);
    if (ImGui::Checkbox ("使用硬體游標###Use Hardware Cursor", &config.input.ui.use_hw_cursor))
    {
      config.input.ui.allow_set_cursor = config.input.ui.use_hw_cursor;
      SK_ImGui_UpdateCursor ();
    }
    if (SK_ImGui_IsItemRightClicked ())
      config.input.ui.allow_show_cursor = !config.input.ui.allow_show_cursor;

    if (ImGui::BeginItemTooltip ())
    {
      ImGui::TextColored (ImVec4 (1.f, 1.f, 1.f, 1.f), "降低 SK 介面中的滑鼠延遲");
      ImGui::Separator   ( );
      ImGui::BulletText  ("啟用後，部分遊戲可能會改用 SK 的游標圖示，而不是遊戲自己的。");
      ImGui::BulletText  ("一般情況下，游標離開 SK 介面後會恢復成遊戲原本使用的游標。");
      ImGui::EndTooltip  ( );
    }
    ImGui::EndGroup     (  );
    ImGui::SameLine     (0.0f, 15);
    ImGui::SeparatorEx  (ImGuiSeparatorFlags_Vertical);
    ImGui::SameLine     (0.0f,  7);
    if (! allow_show_cursor)
    SK_ImGui_BeginDisabled ();
    if (! config.input.cursor.manage)
    {
      if (SK_ImGui_Cursor.force == sk_cursor_state::None)
      {
        if (! SK_ImGui_IsHWCursorVisible)
        {
          if (ImGui::Button (" 強制顯示滑鼠游標 ### Force Mouse Cursor Visible "))
          {
            SK_ImGui_Cursor.force = sk_cursor_state::Visible;

            SK_SendMsgShowCursor (TRUE);
          }
        }

        else
        {
          if (ImGui::Button (" 強制隱藏滑鼠游標 ### Force Mouse Cursor Hidden "))
          {
            SK_ImGui_Cursor.force = sk_cursor_state::Hidden;

            SK_SendMsgShowCursor (FALSE);
          }
        }
      }

      else
      {
        constexpr auto stop_hiding_label  = " 停止強制隱藏游標 ";
        constexpr auto stop_showing_label = " 停止強制顯示游標 ";

        if ( ImGui::Button ( SK_ImGui_Cursor.force ==
                                   sk_cursor_state::Hidden ?
                                         stop_hiding_label :
                                         stop_showing_label ) )
        {
          SK_ImGui_Cursor.force = sk_cursor_state::None;
        }
      }
    }
    
    else ImGui::Checkbox( "鍵盤操作時顯示###Keyboard Activates",
          &config.input.cursor.keys_activate );

    if (! allow_show_cursor)
    SK_ImGui_EndDisabled(  );
    ImGui::EndGroup     (  );
  }
  ImGui::SeparatorText  ("游標邊界");
  ImGui::EndGroup       (  );
  ImGui::TreePush       ("");
  ImGui::PushID         (_ReturnAddress ());

  int  ovr     = 0;
  bool changed = false;

  if (config.window.confine_cursor)
    ovr = 1;
  if (config.window.unconfine_cursor)
    ovr = 2;

  changed |= ImGui::RadioButton ("一般行為###Normal Behavior", &ovr, 0); ImGui::SameLine ();
  changed |= ImGui::RadioButton ("限制在視窗內###Keep Inside",     &ovr, 1); ImGui::SameLine ();

  if (ImGui::BeginItemTooltip ())
  {
    ImGui::Text       ("防止滑鼠游標離開遊戲視窗");
    ImGui::Separator  ();
    ImGui::BulletText ("按下 Alt + Tab 時會解除此視窗鎖定");
    ImGui::EndTooltip ();
  }

  changed |= ImGui::RadioButton ("不限制###Unrestricted",    &ovr, 2);

  ImGui::SetItemTooltip ("防止遊戲把游標限制在視窗內");

  if (! config.window.confine_cursor)
    SK_ImGui_BeginDisabled ();

  ImGui::SameLine    ();
  ImGui::SeparatorEx (ImGuiSeparatorFlags_Vertical);
  ImGui::SameLine    ();

  changed |= ImGui::Checkbox ("避開工作列###Avoid Taskbar", &config.window.clip_taskbar);

  ImGui::SetItemTooltip ("游標移到螢幕邊緣時，防止設為自動隱藏的 Windows 工作列跳出來。"
                         "");

  if (! config.window.confine_cursor)
    SK_ImGui_EndDisabled ();

  if (changed)
  {
    switch (ovr)
    {
      case 0:
        config.window.confine_cursor       = 0;
        config.window.unconfine_cursor     = 0;
        config.input.mouse.prevent_capture = false;
        break;
      case 1:
        config.window.confine_cursor       = 1;
        config.window.unconfine_cursor     = 0;
        config.input.mouse.prevent_capture = false;
        break;
      case 2:
        config.window.confine_cursor       = 0;
        config.window.unconfine_cursor     = 1;
        config.input.mouse.prevent_capture = true;
        break;
    }

    SK_ImGui_AdjustCursor ();
  }

  ImGui::PopID   ();
  ImGui::TreePop ();
}