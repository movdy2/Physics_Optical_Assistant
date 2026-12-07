# One PNG per screen, rendered by `PHY104OpticalAssistant --screenshots`, at the fixed
# 1280x800 window the capture uses and in the theme the capture selects.
#
# `lua tools/compare_screenshots.lua --check build/screenshots` compares a run against
# these files pixel for pixel, and `--update` rewrites them. When the comparison fails,
# the run's own screenshots are in the `ui-screenshots` artifact. A change here is a
# deliberate change to how a screen looks: review the diff, then regenerate with
# `--update` and commit the result alongside the change that caused it.
