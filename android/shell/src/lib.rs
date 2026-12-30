//! A local shell on a pty, joined to underterm's end of the socket pair.
use std::fs::File;
use std::io::{Read, Write};
use std::os::fd::{AsRawFd, FromRawFd};
use std::os::raw::c_void;
use std::os::unix::process::CommandExt;
use std::process::{Command, Stdio};
use std::{env, ptr, thread};

fn pump(mut from: File, mut to: File) {
    let mut buf = [0u8; 65536];
    while let Ok(n) = from.read(&mut buf) {
        if n == 0 || to.write_all(&buf[..n]).is_err() { break; }
    }
}

fn size(fd: i32, cols: i32, rows: i32) {
    let w = libc::winsize { ws_row: rows as u16, ws_col: cols as u16, ws_xpixel: 0, ws_ypixel: 0 };
    unsafe { libc::ioctl(fd, libc::TIOCSWINSZ as _, &w) };
}

fn spawn(app: File, cols: i32, rows: i32) -> std::io::Result<i32> {
    let (mut m, mut s) = (0, 0);
    if unsafe { libc::openpty(&mut m, &mut s, ptr::null_mut(), ptr::null_mut(), ptr::null_mut()) } != 0 {
        return Err(std::io::Error::last_os_error());
    }
    let (master, slave) = unsafe { (File::from_raw_fd(m), File::from_raw_fd(s)) };
    unsafe { libc::fcntl(m, libc::F_SETFD, libc::FD_CLOEXEC) };
    size(m, cols, rows);
    let mut cmd = Command::new("/system/bin/sh");
    cmd.arg("-i")
        .current_dir(env::var("HOME").unwrap_or_else(|_| "/".into()))
        .env("TERM", "xterm-256color")
        .env("COLORTERM", "truecolor")
        .stdin(Stdio::from(slave.try_clone()?))
        .stdout(Stdio::from(slave.try_clone()?))
        .stderr(Stdio::from(slave));
    unsafe {
        cmd.pre_exec(|| {
            libc::setsid();
            libc::ioctl(0, libc::TIOCSCTTY as _, 0);
            Ok(())
        });
    }
    let mut child = cmd.spawn()?;
    let (r, w, a) = (master.try_clone()?, master.try_clone()?, app.try_clone()?);
    thread::spawn(move || pump(r, a));
    thread::spawn(move || pump(app, w));
    thread::spawn(move || child.wait());
    // the master stays open for resizing
    let fd = master.as_raw_fd();
    std::mem::forget(master);
    Ok(fd)
}

#[no_mangle]
pub extern "system" fn Java_dev_tarilka0gg_underterm_Shell_start(_e: *mut c_void, _c: *mut c_void, fd: i32, cols: i32, rows: i32) -> i32 {
    let app = unsafe { File::from_raw_fd(fd) };
    spawn(app, cols, rows).unwrap_or(-1)
}

#[no_mangle]
pub extern "system" fn Java_dev_tarilka0gg_underterm_Shell_resize(_e: *mut c_void, _c: *mut c_void, fd: i32, cols: i32, rows: i32) {
    size(fd, cols, rows);
}
