"""Exercise the actual controller without a board, microphone or Codex session."""

from pathlib import Path
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "presence_codex"))
import presence_hook as hook


class PresenceTests(unittest.TestCase):
    def setUp(self):
        temp = TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.runtime = Path(temp.name)
        self.sent = []

    def send(self, state):
        self.sent.append(state)
        return f"OK {state}"

    def event(self, name, turn="one", tool="a", cwd=ROOT):
        payload = dict(hook_event_name=name, cwd=str(cwd), turn_id=turn, tool_use_id=tool)
        hook.handle(payload, self.runtime, self.send)

    def record(self, active):
        hook.update_recording(active, self.runtime, self.send)

    def test_project_scope(self):
        self.event("UserPromptSubmit", cwd=ROOT.parent)
        self.assertFalse(self.sent)
        self.event("UserPromptSubmit", cwd=ROOT / "firmware")
        self.assertEqual(self.sent, ["THINKING"])

    def test_overlapping_tools(self):
        self.event("UserPromptSubmit")
        self.event("PreToolUse")
        self.event("PreToolUse", tool="b")
        self.event("PostToolUse")
        self.assertEqual(self.sent[-1], "ACTING")
        self.event("PostToolUse", tool="b")
        self.event("Stop")
        self.assertEqual(self.sent[-2:], ["THINKING", "IDLE"])

    def test_out_of_order_tool_callbacks(self):
        self.event("PostToolUse")
        self.event("PreToolUse")
        self.assertEqual(self.sent, ["THINKING", "THINKING"])

    def test_interrupt_during_minimum_pulse(self):
        self.event("PreToolUse")
        with patch.object(hook.time, "sleep", side_effect=lambda _: self.event("Interrupt")):
            self.event("PostToolUse")
        self.event("PreToolUse", tool="late")
        self.assertEqual(self.sent, ["ACTING", "IDLE"])

    def test_replacement_turn_ignores_old_events(self):
        self.event("PreToolUse")
        self.event("UserPromptSubmit", turn="two")
        self.event("PostToolUse")
        self.event("Stop")
        self.assertEqual(self.sent, ["ACTING", "THINKING"])

    def test_recording_restores_current_activity(self):
        self.event("UserPromptSubmit")
        self.record(True)
        self.event("PreToolUse")
        self.assertEqual(self.sent[-1], "LISTENING")
        self.record(False)
        self.assertEqual(self.sent[-1], "ACTING")
        self.record(True)
        self.event("Stop")
        self.assertEqual(self.sent[-1], "LISTENING")
        self.record(False)
        self.assertEqual(self.sent[-1], "IDLE")

    def test_disconnect_does_not_block_the_next_event(self):
        with patch.object(self, "send", side_effect=OSError("disconnected")):
            self.event("UserPromptSubmit")
        self.event("Stop")
        self.assertEqual(self.sent, ["IDLE"])
