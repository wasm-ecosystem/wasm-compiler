const child_process = require("child_process");

const port = 12345;
const binPath = "build_fuzz/bin/vb_debugger_fuzz";
const timeout = Number(process.env.TIMEOUT);
if (!Number.isFinite(timeout) || timeout <= 0 || timeout * 1000 > 2147483647) {
  throw new Error("TIMEOUT must be a positive number of seconds within the Node.js timer limit");
}

child_process.execSync("python --version", { stdio: "inherit" });
child_process.execSync("qemu-system-tricore --version", { stdio: "inherit" });
child_process.execSync("tricore-elf-gdb --version", { stdio: "inherit" });

const children = new Set();
const groups = new Set();
let stopping = false;
let killTimer;
const timeoutTimer = setTimeout(() => {
  console.log("finish fuzz due to timeout");
  stop(0);
}, timeout * 1000);

function signalChildren(signal) {
  for (const pid of groups) {
    try {
      process.kill(-pid, signal);
    } catch (error) {
      if (error.code !== "ESRCH") throw error;
      groups.delete(pid);
    }
  }
}

function stop(code) {
  if (stopping) return;
  stopping = true;
  process.exitCode = code;
  clearTimeout(timeoutTimer);
  signalChildren("SIGTERM");
  if (children.size) {
    killTimer = setTimeout(() => signalChildren("SIGKILL"), 5000);
  }
}

function launch(command, args) {
  const child = child_process.spawn(command, args, { stdio: "inherit", detached: true });
  children.add(child);
  if (child.pid) groups.add(child.pid);
  child.on("error", (error) => {
    console.error(`Cannot start ${command}: ${error.message}`);
    stop(1);
  });
  child.on("exit", (code, signal) => {
    if (!stopping) {
      console.error(`${command} exited unexpectedly (code=${code}, signal=${signal})`);
      stop(1);
    }
  });
  child.on("close", () => {
    children.delete(child);
    if (!children.size) {
      signalChildren(0);
      if (!groups.size) clearTimeout(killTimer);
    }
  });
}

process.on("SIGINT", () => stop(130));
process.on("SIGTERM", () => stop(143));

launch("qemu-system-tricore", [
  "-semihosting", "-display", "none", "-M", "tricore_tsim162", "-kernel", binPath, "-gdb", `tcp::${port}`, "-S",
]);
launch("tricore-elf-gdb", [binPath, "--quiet", "-x", "./fuzz/fuzz_with_debugger/fuzz_init.gdb", "-ex", `start_fuzz ${port}`]);
