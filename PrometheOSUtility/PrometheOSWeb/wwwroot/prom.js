(function () {
    const toastRootId = "prom-toast-root";

    function ensureToastRoot() {
        let root = document.getElementById(toastRootId);
        if (root != null) {
            return root;
        }

        root = document.createElement("div");
        root.id = toastRootId;
        root.className = "prom-toast-root";
        document.body.appendChild(root);
        return root;
    }

    function api(path) {
        if (path.startsWith("/")) {
            return fetch(path);
        }
        return fetch("/api/" + path);
    }

    function toast(message, type) {
        const root = ensureToastRoot();
        const item = document.createElement("div");
        item.className = "prom-toast" + (type ? " prom-toast-" + type : "");
        item.textContent = message;
        root.appendChild(item);

        window.setTimeout(function () {
            item.classList.add("prom-toast-hide");
            window.setTimeout(function () {
                item.remove();
            }, 300);
        }, 3200);
    }

    async function waitForOnline(timeoutMs) {
        const deadline = Date.now() + (timeoutMs || 120000);
        while (Date.now() < deadline) {
            try {
                const response = await api("status.json");
                if (response.ok) {
                    const data = await response.json();
                    if (data.online === true) {
                        return data;
                    }
                }
            } catch (error) {
            }
            await new Promise(function (resolve) {
                window.setTimeout(resolve, 1500);
            });
        }
        throw new Error("Timed out waiting for console.");
    }

    async function rebootAndWait() {
        toast("Rebooting console...");
        await api("reboot");
        toast("Waiting for console to come back online...");
        await waitForOnline();
        toast("Console is back online.", "success");
    }

    async function shutdownConsole() {
        toast("Shutting down console...");
        await api("shutdown");
    }

    function formatBytes(bytes) {
        if (bytes < 1024) {
            return bytes + " B";
        }
        if (bytes < 1024 * 1024) {
            return (bytes / 1024).toFixed(1) + " KB";
        }
        if (bytes < 1024 * 1024 * 1024) {
            return (bytes / (1024 * 1024)).toFixed(1) + " MB";
        }
        return (bytes / (1024 * 1024 * 1024)).toFixed(2) + " GB";
    }

    function decodeFrame(buffer, previous) {
        const header = new DataView(buffer);
        if (buffer.byteLength < 16 || header.getUint8(0) !== 82 || header.getUint8(1) !== 86) {
            throw new Error("Bad remote view frame.");
        }

        const isKey = (header.getUint8(2) & 1) !== 0;
        const width = header.getUint16(12, true);
        const height = header.getUint16(14, true);
        const count = width * height;

        let pixels = previous;
        if (isKey) {
            pixels = new Uint16Array(count);
        } else if (pixels == null || pixels.length !== count) {
            throw new Error("Missing previous frame.");
        }

        const tokens = new Uint16Array(buffer, 16, (buffer.byteLength - 16) >> 1);
        let t = 0;
        let o = 0;
        while (t < tokens.length && o < count) {
            const token = tokens[t++];
            if (token & 0x8000) {
                o += token & 0x7fff;
            } else if (token & 0x4000) {
                const run = token & 0x3fff;
                const value = tokens[t++];
                for (let i = 0; i < run; i++) {
                    pixels[o++] ^= value;
                }
            } else {
                for (let i = 0; i < token; i++) {
                    pixels[o++] ^= tokens[t++];
                }
            }
        }

        return { pixels: pixels, width: width, height: height, seq: header.getUint32(4, true) };
    }

    function paintFrame(frame, image) {
        const output = new Uint32Array(image.data.buffer);
        for (let i = 0; i < frame.length; i++) {
            const value = frame[i];
            const r = (value >> 11) & 31;
            const g = (value >> 5) & 63;
            const b = value & 31;
            output[i] = 0xff000000 | (((b << 3) | (b >> 2)) << 16) | (((g << 2) | (g >> 4)) << 8) | ((r << 3) | (r >> 2));
        }
    }

    async function saveScreenshot() {
        const response = await api("remoteview.bin?base=0&d=0");
        if (!response.ok) {
            throw new Error("Failed to download screenshot.");
        }
        const frame = decodeFrame(await response.arrayBuffer(), null);

        const canvas = document.createElement("canvas");
        canvas.width = frame.width;
        canvas.height = frame.height;
        const context = canvas.getContext("2d");
        const image = context.createImageData(frame.width, frame.height);
        paintFrame(frame.pixels, image);
        context.putImageData(image, 0, 0);

        const blob = await new Promise(function (resolve) {
            canvas.toBlob(resolve, "image/png");
        });
        if (blob == null) {
            throw new Error("Failed to encode screenshot.");
        }

        const url = window.URL.createObjectURL(blob);
        const anchor = document.createElement("a");
        anchor.href = url;
        anchor.download = "screenshot.png";
        document.body.appendChild(anchor);
        anchor.click();
        anchor.remove();
        window.URL.revokeObjectURL(url);
    }

    window.Promethe = {
        api: api,
        toast: toast,
        waitForOnline: waitForOnline,
        rebootAndWait: rebootAndWait,
        shutdownConsole: shutdownConsole,
        formatBytes: formatBytes,
        decodeFrame: decodeFrame,
        paintFrame: paintFrame,
        saveScreenshot: saveScreenshot
    };
})();
