window.onload = function () {
    document.getElementById("year").textContent = new Date().getFullYear();
};

async function screenshot() {
    try {
        await Promethe.saveScreenshot();
    } catch (error) {
        content.innerHTML = "Failed to connect."
    }
}
async function reboot() {
    await fetch("/api/reboot");
}
async function shutdown() {
    await fetch("/api/shutdown");
}
