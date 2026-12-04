// The game's black box (the engine's blackbox.h): a file the launcher names and hands the game
// (TERRAVERSE_BLACKBOX), which the game rewrites once a second with what it was doing. When the
// game dies unasked, `verdict` says how and why, so a SIGKILL (out of memory, systemd-oomd), which
// leaves the game no chance to say anything, still leaves its last second in the session log.
// Versions from before the box ignore the variable; theirs is only the signal.
// apps/cli/src/terra/engine/blackbox.ts is the same for terra and `bun dev`.

use std::path::{Path, PathBuf};

pub const ENV: &str = "TERRAVERSE_BLACKBOX";

/// Beside the session's log: session-<time>.blackbox.txt.
pub fn path(log: &Path) -> PathBuf {
    log.with_extension("blackbox.txt")
}

/// How it ended, as lines for the session log; the box is deleted either way. None for a clean exit.
pub fn verdict(path: &Path, status: &std::process::ExitStatus) -> Option<String> {
    let found = std::fs::read_to_string(path).ok();
    let _ = std::fs::remove_file(path);
    let _ = std::fs::remove_file(path.with_extension("txt.next"));
    if status.success() {
        return None;
    }
    let signal = signal(status);
    let how = match signal {
        Some(s) => format!("killed by {}", name(s)),
        None => format!("exit code {}", status.code().unwrap_or(-1)),
    };
    let mut lines = vec![format!("launcher: the game ended: {how}")];
    if let Some(why) = cause(signal, found.as_deref()) {
        lines.push(format!("launcher: {why}"));
    }
    match found {
        Some(text) => {
            lines.push("launcher: its black box, at most a second before:".into());
            lines.extend(text.trim_end().lines().map(|l| format!("  {l}")));
        }
        None => lines.push("launcher: it left no black box (it died before writing one, or its version has none)".into()),
    }
    Some(lines.join("\n"))
}

/// Why, where the box and the system can tell.
fn cause(signal: Option<i32>, found: Option<&str>) -> Option<String> {
    if let Some(text) = found {
        let before: Option<u64> = field(text, "oom kills").and_then(|v| v.parse().ok());
        let now = field(text, "cgroup").and_then(oom_kills);
        if let (Some(before), Some(now)) = (before, now) {
            if now > before {
                return Some(format!(
                    "the kernel's out-of-memory killer took {} process(es) in its cgroup since the box was written: it ran out of memory",
                    now - before
                ));
            }
        }
    }
    let limit = found.and_then(|text| field(text, "realtime limit"));
    match (signal, limit) {
        (Some(9), Some(limit)) => Some(format!(
            "SIGKILL, with a realtime limit of {limit} µs on the process: likely the kernel's, which logs nothing (the engine's realtime.h); else systemd-oomd, or a kill -9"
        )),
        (Some(9), None) => Some("SIGKILL, and no out-of-memory kill counted in its cgroup: systemd-oomd (it kills whole groups), or a kill -9".into()),
        (Some(_), _) => Some("a crash: its report (crash-<time>.txt) is beside debug.txt, and the backtrace is above".into()),
        (None, _) => None,
    }
}

fn field<'a>(text: &'a str, key: &str) -> Option<&'a str> {
    text.lines().find_map(|l| l.strip_prefix(key)?.strip_prefix(": "))
}

fn oom_kills(group: &str) -> Option<u64> {
    let events = std::fs::read_to_string(Path::new(group).join("memory.events")).ok()?;
    events.lines().find_map(|l| l.strip_prefix("oom_kill ")?.trim().parse().ok())
}

fn signal(status: &std::process::ExitStatus) -> Option<i32> {
    #[cfg(unix)]
    {
        use std::os::unix::process::ExitStatusExt;
        status.signal()
    }
    #[cfg(not(unix))]
    {
        let _ = status;
        None
    }
}

fn name(signal: i32) -> String {
    match signal {
        4 => "SIGILL".into(),
        5 => "SIGTRAP".into(),
        6 => "SIGABRT".into(),
        7 => "SIGBUS".into(),
        8 => "SIGFPE".into(),
        9 => "SIGKILL".into(),
        11 => "SIGSEGV".into(),
        15 => "SIGTERM".into(),
        n => format!("signal {n}"),
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn reads_the_box_fields() {
        let text = "terraverse black box\ncgroup: /sys/fs/cgroup/x\noom kills: 3\n\nmemory\n";
        assert_eq!(field(text, "cgroup"), Some("/sys/fs/cgroup/x"));
        assert_eq!(field(text, "oom kills"), Some("3"));
        assert_eq!(field(text, "memory"), None);
    }

    #[test]
    fn keeps_the_box_beside_the_log() {
        assert_eq!(path(Path::new("/l/session-2026.log")), PathBuf::from("/l/session-2026.blackbox.txt"));
    }
}
