"""Source-level regression: native install code depends on ARM64/LSPosed."""
import pathlib
import re
import unittest

SOURCE = (pathlib.Path(__file__).resolve().parents[1] / 'native/native_entry.c').read_text()


class LayoutInstallRetryTest(unittest.TestCase):
    def test_pad_count_success_does_not_end_observer_installation(self):
        # A second library event must retry the missing layout observers
        # without entering the pad count or unrelated one-time install path.
        retry = re.search(r'if \(g_installed\) \{(.*?)\n    \}', SOURCE, re.S)
        self.assertIsNotNone(retry, 'count installed is not layout pipeline ready')
        self.assertIn('install_layout_observers(api, &lib, strict)', retry.group(1))
        self.assertIn('!layout_dart_observers_ready()', retry.group(1))
        self.assertIn('g_hook_pin_ok', retry.group(1))
        self.assertIn('update_layout_ready()', retry.group(1))
        self.assertIn('return;', retry.group(1))

    def test_continuation_retry_does_not_require_reinstalling_prologue(self):
        helper = re.search(r'static void install_layout_observers\(.*?\n\}', SOURCE, re.S)
        self.assertIsNotNone(helper)
        self.assertIn('if (*observers[i].orig) continue;', helper.group())
        self.assertIn('if (!target || *observers[i].orig) continue;', helper.group())
        self.assertRegex(helper.group(), r'\n    install_layout_continuation\(api\);')
        self.assertIn('g_orig_process_mid', SOURCE)
        self.assertIn('memcmp(mid_words', SOURCE)


if __name__ == '__main__':
    unittest.main()
