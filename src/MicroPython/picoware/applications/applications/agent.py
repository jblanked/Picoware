"""Picoware Agent - LLM-powered assistant with chat GUI."""

import micropython
from micropython import const
from picoware.system.buttons import (
    BUTTON_UP,
    BUTTON_DOWN,
    BUTTON_CENTER,
    BUTTON_BACK,
    BUTTON_D,
)
from picoware.system.colors import TFT_WHITE, TFT_DARKGREY
from picoware.system.decorator import storage_required, wifi_required
from picoware.system.agent.session import Session

STATE_MENU = const(0)
STATE_CHAT = const(1)
STATE_PROCESSING = const(2)
STATE_TYPE = const(3)
STATE_SETTINGS = const(4)
STATE_SETTINGS_PROVIDER = const(5)
STATE_SETTINGS_MODEL = const(6)
STATE_SETTINGS_THINKING = const(7)
STATE_SESSIONS = const(8)

_agent = None
_menu = None
_state = STATE_MENU
_conversation = None
_mode_label = ""
_agent_mode = None
_scroll_offset = 0
_max_scroll = 0
_settings_menu = None
_settings = None
_choice = None
_sessions_menu = None
_session_ids = None
_session_labels = None
_session_id = None
_loading = None


@micropython.native
def _wrap_text(text: str, max_chars: int):
    """Wrap text to max_chars per line, preserving words.

    Args:
        text (str): The text to wrap.
        max_chars (int): Maximum characters per line.

    Returns:
        list: Wrapped lines of text.
    """
    if not text:
        return [""]
    lines = []
    for paragraph in text.split("\n"):
        words = paragraph.split(" ")
        cur = ""
        for w in words:
            if len(w) > max_chars:
                if cur:
                    lines.append(cur)
                    cur = ""
                for i in range(0, len(w), max_chars):
                    lines.append(w[i : i + max_chars])
                continue
            trial = (cur + " " + w) if cur else w
            if len(trial) <= max_chars:
                cur = trial
            else:
                lines.append(cur)
                cur = w
        if cur:
            lines.append(cur)
    return lines if lines else [""]


def _chat_layout(view_manager):
    """Return layout metrics derived from screen size and default font.

    Args:
        view_manager (ViewManager): The view manager context.

    Returns:
        tuple: Header/prompt/chat geometry and font metrics.
    """
    draw = view_manager.draw
    w, h = draw.size.x, draw.size.y

    font = draw.get_font(draw.font)

    header_h = max(22, h * 8 // 100)
    prompt_h = max(26, h * 11 // 100)
    chat_y = header_h + 2
    chat_h = h - header_h - prompt_h - 4

    bubble_w = w * 78 // 100
    pad = max(4, w // 60)
    text_w = bubble_w - pad * 2
    char_w = font.width + font.spacing
    max_chars = text_w // char_w if char_w > 0 else draw.scale_x(30)

    return header_h, prompt_h, chat_y, chat_h, max_chars, font, bubble_w, pad


@micropython.native
def _draw_bubble(
    draw, x, y, w, text_lines, font, bg_color, text_color, pad, clip_top=0
):
    """Draw a rounded-rect bubble clipped to screen bounds.

    Args:
        draw (Draw): The drawing context.
        x (int): Left position of the bubble.
        y (int): Top position of the bubble.
        w (int): Width of the bubble.
        text_lines (list): Lines of text to draw.
        font (Font): The font to use.
        bg_color (int): Bubble background color.
        text_color (int): Text color.
        pad (int): Inner padding in pixels.
        clip_top (int): Y position to clip lines above. Defaults to 0.

    Returns:
        int: The next Y position after the bubble.
    """
    line_h = font.height + draw.scale_y(3)
    screen_h = draw.size.y

    # Clip top -- skip lines above clip_top (e.g. under the header)
    if y < clip_top:
        skip = (clip_top - y + line_h - 1) // line_h
        if skip >= len(text_lines):
            return y
        text_lines = text_lines[skip:]
        y = clip_top

    bubble_h = line_h * len(text_lines) + pad * 2

    if y >= screen_h or bubble_h <= 0:
        return y
    if y + bubble_h > screen_h:
        bubble_h = screen_h - y

    draw._fill_round_rectangle(x, y, w, bubble_h, draw.scale_x(6), bg_color)

    ty = y + pad
    for line in text_lines:
        if ty + line_h > screen_h:
            break
        draw._text(x + pad, ty, line, text_color, font.size)
        ty += line_h

    return y + bubble_h + draw.scale_y(4)


@micropython.native
def _render_chat(view_manager):
    """Draw conversation as chat bubbles with scroll and prompt bar.

    Args:
        view_manager (ViewManager): The view manager context.
    """
    draw = view_manager.draw
    w, h = draw.size.x, draw.size.y
    bg = view_manager.background_color
    sel = view_manager.selected_color

    header_h, prompt_h, chat_y, chat_h, max_chars, font, bubble_w, pad = _chat_layout(
        view_manager
    )

    global _scroll_offset, _max_scroll

    draw.fill_screen(bg)

    # Header
    draw._fill_rectangle(0, 0, w, header_h, sel)
    draw._text(pad, (header_h - font.height) // 2, _mode_label, TFT_WHITE, font.size)
    if _conversation:
        draw._text(
            w - pad - font.width * 2,
            (header_h - font.height) // 2,
            "++" if _scroll_offset > 0 else "  ",
            TFT_DARKGREY,
            font.size,
        )

    # Build line list
    all_lines = []
    for msg in _conversation:
        wrapped = _wrap_text(msg["content"], max_chars)
        is_user = msg["role"] == "user"
        for line in wrapped:
            all_lines.append((line, is_user))
        all_lines.append(("", None))

    if all_lines and all_lines[-1][1] is None:
        all_lines.pop()

    # Content height
    line_h = font.height + draw.scale_y(3)
    gap_h = pad * 2 + draw.scale_y(4)
    total_h = 0
    i = 0
    while i < len(all_lines):
        _, is_user = all_lines[i]
        if is_user is None:
            total_h += draw.scale_y(6)
            i += 1
            continue
        j = i
        while j < len(all_lines) and all_lines[j][1] == is_user:
            j += 1
        total_h += line_h * (j - i) + gap_h
        i = j

    _max_scroll = max(0, total_h - chat_h) // line_h if line_h else 0
    _scroll_offset = min(_scroll_offset, _max_scroll)
    _scroll_offset = max(_scroll_offset, 0)

    # Draw bubbles
    scroll_px = _scroll_offset * line_h
    cur_y = chat_y - scroll_px

    i = 0
    while i < len(all_lines):
        _, is_user = all_lines[i]
        if is_user is None:
            cur_y += draw.scale_y(6)
            i += 1
            continue

        j = i
        while j < len(all_lines) and all_lines[j][1] == is_user:
            j += 1
        block = [t for t, _ in all_lines[i:j]]

        block_h = line_h * len(block) + gap_h
        visible = (cur_y + block_h > chat_y) and (cur_y < chat_y + chat_h)

        if visible:
            if is_user:
                bx = w - bubble_w - pad
            else:
                bx = pad
            _draw_bubble(
                draw,
                bx,
                cur_y,
                bubble_w,
                block,
                font,
                view_manager.selected_color if is_user else TFT_DARKGREY,
                TFT_WHITE,
                pad,
                clip_top=chat_y,
            )

        cur_y += block_h
        i = j

    draw.swap()


def _show_thinking(view_manager):
    """Clear screen and display a centred thinking indicator.

    Args:
        view_manager (ViewManager): The view manager context.
    """
    global _loading
    if _loading is None:
        from picoware.gui.loading import Loading

        _loading = Loading(
            view_manager.draw,
            view_manager.foreground_color,
            view_manager.background_color,
        )
        _loading.text = "Thinking..."
    if _loading is not None:
        _loading.animate()


def _set_settings(view_manager):
    """Load or create the agent settings.

    Args:
        view_manager (ViewManager): The view manager context.
    """
    global _settings
    s = view_manager.storage
    if not s.exists("picoware/settings/current_agent.json"):
        from picoware.system.agent.llm import DEEPSEEK, LLM

        _settings = {
            "model": LLM(view_manager.storage, DEEPSEEK).model,
            "provider": DEEPSEEK,
            "thinking": "none",
        }
        _save_settings(view_manager)
    else:
        _settings = s.deserialize("picoware/settings/current_agent.json")


def _save_settings(view_manager) -> bool:
    """Persist the current agent settings to storage.

    Args:
        view_manager (ViewManager): The view manager context.

    Returns:
        bool: True on success.
    """
    if _settings is None:
        return False
    s = view_manager.storage
    return s.serialize(_settings, "picoware/settings/current_agent.json")


def _start_agent(
    view_manager, mode: int, mode_label: str, session_id: str = None
) -> bool:
    """Create an agent and load or create its conversation session.

    Args:
        view_manager (ViewManager): The view manager context.
        mode (int): The agent mode to use.
        mode_label (str): The label shown in the chat header.
        session_id (str or None): Existing session ID to load.

    Returns:
        bool: True if the agent and session were initialized.
    """
    from picoware.system.agent.agent import Agent
    from picoware.system.agent.llm import LLM

    global _agent, _agent_mode, _mode_label, _conversation, _session_id

    try:
        session = Session(view_manager, session_id=session_id)
        if session_id is None and not session.update([]):
            return False

        if _agent is not None:
            del _agent
        _agent = Agent(
            view_manager,
            mode,
            LLM(view_manager.storage, _settings["provider"], _settings["model"]),
        )
        _agent_mode = mode
        _mode_label = mode_label
        _session_id = session.id
        _conversation = session.conversation
        return True
    except Exception as exc:
        view_manager.log("[Agent] Failed to initialize session: %s" % str(exc))
        return False


def _start_sessions_menu(view_manager) -> None:
    """Build and display the stored agent sessions menu.

    Args:
        view_manager (ViewManager): The view manager context.
    """
    from picoware.gui.menu import Menu

    global _state, _sessions_menu, _session_ids, _session_labels

    _session_ids = Session.ls(view_manager.storage)
    _session_ids.sort()
    _session_labels = []
    for session_id in _session_ids:
        if not Session.exists(view_manager.storage, session_id):
            continue
        label = session_id
        try:
            stored_session = Session.get_conversation(
                view_manager.storage, session_id=session_id
            )
            for message in stored_session:
                if message.get("role") != "user":
                    continue
                content = message.get("content", "")
                if not isinstance(content, str):
                    continue
                preview = " ".join(content.strip().split())
                if len(preview) > 20:
                    preview = preview[:20] + "..."
                if preview:
                    label = session_id + " - " + preview
                break
        except Exception as e:
            view_manager.log(
                "[Agent] Failed to load session preview for %s: %s"
                % (session_id, str(e))
            )
        _session_labels.append(label)

    if _sessions_menu is not None:
        del _sessions_menu

    draw = view_manager.draw
    _sessions_menu = Menu(
        draw,
        "Sessions",
        0,
        draw.size.y,
        text_color=view_manager.foreground_color,
        background_color=view_manager.background_color,
        selected_color=view_manager.selected_color,
    )
    if _session_ids:
        for label in _session_labels:
            _sessions_menu.add_item(label)
    else:
        _sessions_menu.add_item("No sessions found")

    _state = STATE_SESSIONS
    _sessions_menu.draw()


def _open_session(view_manager) -> bool:
    """Load the selected session and open it in chat mode.

    Args:
        view_manager (ViewManager): The view manager context.

    Returns:
        bool: True if the session was opened.
    """
    if not _session_ids:
        return False

    index = _sessions_menu.selected_index
    if index < 0 or index >= len(_session_ids):
        return False

    from picoware.system.agent.agent import MODE_CHAT

    if not _start_agent(view_manager, MODE_CHAT, "Chat", _session_ids[index]):
        view_manager.alert("Could not open session", False)
        _sessions_menu.draw()
        return False

    global _scroll_offset, _max_scroll, _state
    _scroll_offset = 32767
    _max_scroll = 0
    _state = STATE_CHAT
    _render_chat(view_manager)
    return True


def _get_llm_providers() -> list:
    """Return a list of available LLM providers."""
    from picoware.system.agent.llm import LLM

    return LLM.providers()


def _get_llm_models(view_manager, llm_id: int) -> list:
    """Return a list of models for the specified LLM provider.

    Args:
        view_manager (ViewManager): The view manager context.
        llm_id (int): The provider ID.

    Returns:
        list: Available model names.
    """
    from picoware.system.agent.llm import LLM

    return LLM(view_manager.storage, llm_id).models


def _start_settings_menu(view_manager):
    """Show the agent settings menu.

    Args:
        view_manager (ViewManager): The view manager context.
    """
    from picoware.gui.menu import Menu

    global _state, _settings_menu
    _state = STATE_SETTINGS
    if _settings_menu is not None:
        _settings_menu.draw()
        return
    _settings_menu = Menu(
        view_manager.draw,
        "Settings",
        0,
        view_manager.draw.size.y,
        text_color=view_manager.foreground_color,
        background_color=view_manager.background_color,
        selected_color=view_manager.selected_color,
    )
    _settings_menu.add_item("Agent Provider")
    _settings_menu.add_item("Agent Model")
    _settings_menu.add_item("Agent Thinking")
    _settings_menu.draw()


def _open_provider_choice(view_manager):
    """Open a Choice sub-view for selecting the LLM provider.

    Args:
        view_manager (ViewManager): The view manager context.
    """
    global _state, _choice
    from picoware.gui.choice import Choice
    from picoware.system.vector import Vector
    from picoware.system.agent.llm import LLM

    draw = view_manager.draw
    draw.fill_screen(view_manager.background_color)
    if _choice is not None:
        del _choice
        _choice = None

    provider_ids = _get_llm_providers()
    provider_names = [LLM.provider_name(pid) for pid in provider_ids]
    current_provider = _settings["provider"]
    try:
        initial_idx = provider_ids.index(current_provider)
    except ValueError:
        initial_idx = 0

    _choice = Choice(
        draw,
        Vector(0, 0),
        draw.size,
        "Agent Provider",
        provider_names,
        initial_idx,
        view_manager.foreground_color,
        view_manager.background_color,
    )
    _choice.draw()
    _state = STATE_SETTINGS_PROVIDER


def _open_model_choice(view_manager):
    """Open a Choice sub-view for selecting the LLM model.

    Args:
        view_manager (ViewManager): The view manager context.
    """
    global _state, _choice
    from picoware.gui.choice import Choice
    from picoware.system.vector import Vector

    draw = view_manager.draw
    draw.fill_screen(view_manager.background_color)
    if _choice is not None:
        del _choice
        _choice = None

    models = _get_llm_models(view_manager, _settings["provider"])
    current_model = _settings["model"]
    try:
        initial_idx = models.index(current_model)
    except ValueError:
        initial_idx = 0

    _choice = Choice(
        draw,
        Vector(0, 0),
        draw.size,
        "Agent Model",
        models,
        initial_idx,
        view_manager.foreground_color,
        view_manager.background_color,
    )
    _choice.draw()
    _state = STATE_SETTINGS_MODEL


def _open_thinking_choice(view_manager):
    """Open a Choice sub-view for selecting the LLM thinking level.

    Args:
        view_manager (ViewManager): The view manager context.
    """
    global _state, _choice
    from picoware.gui.choice import Choice
    from picoware.system.vector import Vector

    draw = view_manager.draw
    draw.fill_screen(view_manager.background_color)
    if _choice is not None:
        del _choice
        _choice = None

    thinking_levels = ["none", "low", "medium", "high", "max"]
    current_thinking = _settings.get("thinking", "none")
    try:
        initial_idx = thinking_levels.index(current_thinking)
    except ValueError:
        initial_idx = 0

    _choice = Choice(
        draw,
        Vector(0, 0),
        draw.size,
        "Agent Thinking Level",
        thinking_levels,
        initial_idx,
        view_manager.foreground_color,
        view_manager.background_color,
    )
    _choice.draw()
    _state = STATE_SETTINGS_THINKING


def _back_to_settings_menu(view_manager):
    """Clean up the Choice sub-view and return to the settings menu.

    Args:
        view_manager (ViewManager): The view manager context.
    """
    global _state, _choice

    draw = view_manager.draw
    draw.fill_screen(view_manager.background_color)

    if _choice is not None:
        del _choice
        _choice = None

    _state = STATE_SETTINGS
    if _settings_menu is not None:
        _settings_menu.draw()


@storage_required
@wifi_required
def start(view_manager) -> bool:
    """Build main menu. Return True on success.

    Args:
        view_manager (ViewManager): The view manager context.

    Returns:
        bool: True on success.
    """
    from picoware.system.boards import BOARD_HAS_ESP32

    if BOARD_HAS_ESP32 == 0:
        view_manager.freq(True)

    from picoware.gui.menu import Menu

    global _state, _conversation, _menu, _scroll_offset, _max_scroll
    global _session_id, _sessions_menu, _session_ids, _session_labels
    _state = STATE_MENU
    _conversation = []
    _scroll_offset = 0
    _max_scroll = 0
    _session_id = None
    _sessions_menu = None
    _session_ids = []
    _session_labels = []

    view_manager.storage.mkdir("picoware/agent")
    view_manager.storage.mkdir("picoware/agent/sessions")

    _menu = Menu(
        view_manager.draw,
        "Picoware Agent",
        0,
        view_manager.draw.size.y,
        text_color=view_manager.foreground_color,
        background_color=view_manager.background_color,
        selected_color=view_manager.selected_color,
    )
    _menu.add_item("Chat")
    _menu.add_item("App Creator")
    _menu.add_item("Device Manager")
    _menu.add_item("Settings")
    _menu.add_item("Sessions")
    _menu.draw()

    view_manager.input_manager.reset()

    _set_settings(view_manager)
    return True


def run(view_manager) -> None:
    """Main frame handler, delegates to current state.

    Args:
        view_manager (ViewManager): The view manager context.
    """
    global _state, _agent, _agent_mode, _mode_label, _conversation
    global _scroll_offset, _max_scroll

    btn = view_manager.button

    if _state == STATE_MENU:
        if btn == BUTTON_UP:
            _menu.scroll_up()
        elif btn == BUTTON_DOWN:
            _menu.scroll_down()
        elif btn == BUTTON_CENTER:
            idx = _menu.selected_index
            if idx == 3:
                _start_settings_menu(view_manager)
                return
            if idx == 4:
                _start_sessions_menu(view_manager)
                return
            from picoware.system.agent.agent import (
                MODE_CHAT,
                MODE_APP_CREATOR,
                MODE_DEVICE_MANAGER,
            )

            if idx == 0:
                mode = MODE_CHAT
                mode_label = "Chat"
            elif idx == 1:
                mode = MODE_APP_CREATOR
                mode_label = "App Creator"
            elif idx == 2:
                mode = MODE_DEVICE_MANAGER
                mode_label = "Device Manager"
            else:
                view_manager.alert("Invalid selection", False)
                _state = STATE_MENU
                _menu.draw()
                return

            if not _start_agent(view_manager, mode, mode_label):
                view_manager.alert("Could not create session", False)
                _menu.draw()
                return
            _conversation = []
            _scroll_offset = 0
            _max_scroll = 0
            _state = STATE_CHAT
            _render_chat(view_manager)
        elif btn == BUTTON_BACK:
            view_manager.back()

    elif _state == STATE_SETTINGS:
        if btn == BUTTON_BACK:
            _back_to_settings_menu(view_manager)
            _state = STATE_MENU
            _menu.draw()
        elif btn == BUTTON_UP:
            _settings_menu.scroll_up()
        elif btn == BUTTON_DOWN:
            _settings_menu.scroll_down()
        elif btn == BUTTON_CENTER:
            idx = _settings_menu.selected_index
            if idx == 0:
                _open_provider_choice(view_manager)
            elif idx == 1:
                _open_model_choice(view_manager)
            elif idx == 2:
                _open_thinking_choice(view_manager)

    elif _state == STATE_SESSIONS:
        if btn == BUTTON_BACK:
            _state = STATE_MENU
            _menu.draw()
        elif btn == BUTTON_UP:
            _sessions_menu.scroll_up()
        elif btn == BUTTON_DOWN:
            _sessions_menu.scroll_down()
        elif btn == BUTTON_CENTER:
            _open_session(view_manager)
        elif btn == BUTTON_D:
            if view_manager.alert("Delete session?"):
                Session.delete_index(
                    view_manager.storage, _sessions_menu.selected_index
                )
                _start_sessions_menu(view_manager)

    elif _state == STATE_SETTINGS_PROVIDER:
        if btn == BUTTON_BACK:
            _back_to_settings_menu(view_manager)
        elif btn == BUTTON_UP:
            _choice.scroll_up()
        elif btn == BUTTON_DOWN:
            _choice.scroll_down()
        elif btn == BUTTON_CENTER:
            provider_ids = _get_llm_providers()
            selected_provider = provider_ids[_choice.state]
            _settings["provider"] = selected_provider
            from picoware.system.agent.llm import LLM

            llm = LLM(view_manager.storage, selected_provider)
            _settings["model"] = llm.model
            _save_settings(view_manager)
            _back_to_settings_menu(view_manager)

    elif _state == STATE_SETTINGS_MODEL:
        if btn == BUTTON_BACK:
            _back_to_settings_menu(view_manager)
        elif btn == BUTTON_UP:
            _choice.scroll_up()
        elif btn == BUTTON_DOWN:
            _choice.scroll_down()
        elif btn == BUTTON_CENTER:
            models = _get_llm_models(view_manager, _settings["provider"])
            _settings["model"] = models[_choice.state]
            _save_settings(view_manager)
            _back_to_settings_menu(view_manager)

    elif _state == STATE_SETTINGS_THINKING:
        if btn == BUTTON_BACK:
            _back_to_settings_menu(view_manager)
        elif btn == BUTTON_UP:
            _choice.scroll_up()
        elif btn == BUTTON_DOWN:
            _choice.scroll_down()
        elif btn == BUTTON_CENTER:
            thinking_levels = ["none", "low", "medium", "high", "max"]
            _settings["thinking"] = thinking_levels[_choice.state]
            _save_settings(view_manager)
            _back_to_settings_menu(view_manager)

    elif _state == STATE_CHAT:
        if btn == BUTTON_UP:
            if _scroll_offset > 0:
                _scroll_offset -= 1
                _render_chat(view_manager)
        elif btn == BUTTON_DOWN:
            if _scroll_offset < 999 and _scroll_offset != _max_scroll:
                _scroll_offset += 1
                _render_chat(view_manager)
        elif btn == BUTTON_BACK:
            _state = STATE_MENU
            _menu.draw()
        elif btn != -1:
            kb = view_manager.keyboard
            kb.reset()
            kb.title = _mode_label
            inp = view_manager.input_manager
            if btn != BUTTON_CENTER:
                kb.response = inp.button_to_char(btn)
            _state = STATE_TYPE
            view_manager.reset_input()
            view_manager.keyboard.run(force=True)

    elif _state == STATE_TYPE:
        kb = view_manager.keyboard
        if not kb.run():
            # exit back to chat
            _state = STATE_CHAT
            _render_chat(view_manager)
            return

        if not kb.is_finished:
            return

        user_text = (kb.response or "").strip()

        if user_text:
            if not _agent.run_session_async(_session_id, user_text):
                _conversation.append(
                    {
                        "role": "assistant",
                        "content": "Error: Failed to run session asynchronously.",
                    }
                )
                _render_chat(view_manager)
                return
            _state = STATE_PROCESSING
            return

        _state = STATE_CHAT
        _render_chat(view_manager)

    elif _state == STATE_PROCESSING:
        if btn == BUTTON_BACK:
            _state = STATE_CHAT
            _render_chat(view_manager)
            return
        if _agent.in_progress:
            _show_thinking(view_manager)
            return
        _loading.stop()
        try:
            result = _agent.response
            if isinstance(result, dict):
                _conversation = result["conversation"]
                if result["status"] != "completed" and (
                    not _conversation
                    or _conversation[-1].get("content") != result["message"]
                ):
                    _conversation.append(
                        {
                            "role": "assistant",
                            "content": result["message"],
                        }
                    )
            else:
                # text-only response
                _conversation.append(
                    {
                        "role": "assistant",
                        "content": str(result or "No response from agent."),
                    }
                )
        except Exception as exc:
            _conversation.append(
                {
                    "role": "assistant",
                    "content": "Error: " + str(exc),
                }
            )
        _scroll_offset = 32767
        _state = STATE_CHAT
        _render_chat(view_manager)


def stop(view_manager) -> None:
    """Tear down widgets and agent, reset state.

    Args:
        view_manager (ViewManager): The view manager context.
    """
    from picoware.system.boards import BOARD_HAS_ESP32
    from gc import collect

    global _agent, _menu, _conversation, _scroll_offset, _max_scroll
    global _settings_menu, _settings, _choice, _sessions_menu
    global _session_ids, _session_labels, _session_id

    _save_settings(view_manager)

    _conversation = None
    _scroll_offset = 0
    _max_scroll = 0
    _session_ids = None
    _session_labels = None
    _session_id = None

    if _agent is not None:
        del _agent
        _agent = None
    if _menu is not None:
        del _menu
        _menu = None
    if _settings_menu is not None:
        del _settings_menu
        _settings_menu = None
    if _choice is not None:
        del _choice
        _choice = None
    if _sessions_menu is not None:
        del _sessions_menu
        _sessions_menu = None
    if _settings is not None:
        del _settings
        _settings = None

    if BOARD_HAS_ESP32 == 0:
        view_manager.freq(False)

    collect()
