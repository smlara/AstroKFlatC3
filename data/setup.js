// Pagina de configuracion del AstroK Panel. La luz y la tapa van por la API
// Alpaca del propio equipo; la configuracion y la calibracion, por /api/setup.

const ALPACA = "/api/v1/covercalibrator/0/";
const JOG_STEPS = [-200, -50, -10, 10, 50, 200];
const CENTER_US = 1500;

let T = {};                // textos del idioma actual
let config = {};
let state = null;
let transaction = 0;
let brightnessBusy = false;
let brightnessTouched = 0;

function t(key) { return T[key] || key; }

// ---------------------------------------------------------------- idioma

async function setLanguage(lang) {
    localStorage.setItem("language", lang);
    await translatePage();
    toggleMenu(true);
    showState();
}

async function translatePage() {
    const available = ["en", "es"];
    let lang = localStorage.getItem("language") || (navigator.language || "").split("-")[0];
    if (!available.includes(lang)) lang = "en";
    document.documentElement.lang = lang;
    try {
        T = await (await fetch(`/locales/${lang}.json`)).json();
    } catch (e) {
        T = {};
    }
    document.querySelectorAll("[data-i18n]").forEach(el => {
        const k = el.getAttribute("data-i18n");
        if (T[k]) el.textContent = T[k];
    });
    document.querySelectorAll("[data-i18n-placeholder]").forEach(el => {
        const k = el.getAttribute("data-i18n-placeholder");
        if (T[k]) el.setAttribute("placeholder", T[k]);
    });
}

// ---------------------------------------------------------------- interfaz

function switchTab(id) {
    document.querySelectorAll(".tab-content").forEach(el => el.classList.remove("active"));
    document.querySelectorAll(".nav-btn").forEach(el => el.classList.remove("active"));
    document.getElementById("tab-" + id).classList.add("active");
    document.getElementById("btn-tab-" + id).classList.add("active");
    toggleMenu(true);
}

function toggleMenu(close) {
    const links = document.getElementById("nav-links");
    if (window.innerWidth > 600) return;
    if (close === true) links.classList.remove("active");
    else links.classList.toggle("active");
}

function openModal(id) {
    if (id === "about-modal" && state) {
        document.getElementById("firmware-version").textContent = state.firmware + " (" + state.variant + ")";
        document.getElementById("device-name").textContent = state.name;
    }
    document.getElementById(id).style.display = "block";
}

function closeModal(id) { document.getElementById(id).style.display = "none"; }

function togglePassword(id, button) {
    const input = document.getElementById(id);
    const hidden = input.type === "password";
    input.type = hidden ? "text" : "password";
    button.textContent = hidden ? "🙈" : "👁️";
}

function message(id, text, error) {
    const el = document.getElementById(id);
    el.textContent = text;
    el.style.color = error ? "#c0392b" : "#1e8449";
    if (text) setTimeout(() => { if (el.textContent === text) el.textContent = ""; }, 5000);
}

// ---------------------------------------------------------------- equipo

async function alpacaPut(method, params = {}) {
    const body = new URLSearchParams(Object.assign({ ClientID: 1, ClientTransactionID: ++transaction }, params));
    const res = await fetch(ALPACA + method, { method: "PUT", body });
    if (!res.ok) throw new Error(await res.text());
    const data = await res.json();
    if (data.ErrorNumber !== 0) throw new Error(data.ErrorMessage);
}

async function refreshState() {
    try {
        state = await (await fetch("/api/setup/state")).json();
        showState();
    } catch (e) {
        // Equipo reiniciando o fuera de alcance: se reintenta en la siguiente vuelta.
    }
}

function coverText(s) {
    if (s.moving) return t("coverMoving");
    return [t("coverUnknown"), t("coverClosed"), t("coverOpen"), t("coverNotCalibrated")][s.coverState] || "-";
}

function showState() {
    if (!state) return;
    document.getElementById("light-state").textContent = state.on ? t("lightOn") : t("lightOff");
    document.getElementById("network-now").textContent = state.network;

    // El encoder del equipo tambien cambia el brillo; no se pisa el que se
    // esta eligiendo aqui.
    if (!brightnessBusy && Date.now() - brightnessTouched > 1500) {
        const pct = Math.round(state.brightness * 100 / 255);
        document.getElementById("brightness").value = pct;
        document.getElementById("brightness-value").textContent = pct;
    }

    document.getElementById("cover-section").classList.toggle("hidden", !state.cover);
    document.getElementById("btn-tab-cover").classList.toggle("hidden", !state.cover);
    if (!state.cover) return;

    document.getElementById("cover-state").textContent = coverText(state);
    const us = v => v ? v + " µs" : "-";
    document.getElementById("pulse-now").textContent = us(state.pulse);
    document.getElementById("pulse-closed").textContent = us(state.closed);
    document.getElementById("pulse-open").textContent = us(state.open);

    // Saltos solo con la posicion conocida; el centro, solo la primera vez.
    const free = !state.moving;
    document.querySelectorAll(".jog").forEach(b => b.disabled = !free || !state.pulse);
    document.getElementById("btn-center").disabled = !free || !!state.pulse;
}

function brightnessInput() {
    brightnessTouched = Date.now();
    document.getElementById("brightness-value").textContent = document.getElementById("brightness").value;
}

// Con la luz encendida, soltar el deslizador cambia el brillo al momento.
async function brightnessChange() {
    brightnessTouched = Date.now();
    if (!state || !state.on) return;
    await lightOn();
}

async function lightOn() {
    let pct = parseInt(document.getElementById("brightness").value);
    if (pct === 0) {
        pct = 100;
        document.getElementById("brightness").value = pct;
        document.getElementById("brightness-value").textContent = pct;
    }
    brightnessBusy = true;
    try {
        await alpacaPut("calibratoron", { Brightness: Math.round(pct * 255 / 100) });
        message("panel-msg", "");
    } catch (e) {
        message("panel-msg", t("coverNotClosed"), true);
    } finally {
        brightnessBusy = false;
        brightnessTouched = Date.now();
        refreshState();
    }
}

async function lightOff() {
    try { await alpacaPut("calibratoroff"); } catch (e) { message("panel-msg", e.message, true); }
    refreshState();
}

async function coverAction(method) {
    try { await alpacaPut(method); } catch (e) { message("panel-msg", e.message, true); }
    refreshState();
}

async function servo(params) {
    const res = await fetch("/api/setup/servo", { method: "POST", body: new URLSearchParams(params) });
    if (!res.ok) throw new Error(await res.text());
    state = await res.json();
    showState();
}

async function jog(delta) {
    if (!state || !state.pulse) return;
    const us = Math.max(500, Math.min(2500, state.pulse + delta));
    try { await servo({ action: "jog", us }); } catch (e) { message("cover-msg", e.message, true); }
}

async function jogCenter() {
    if (!confirm(t("centerConfirm"))) return;
    try { await servo({ action: "jog", us: CENTER_US }); } catch (e) { message("cover-msg", e.message, true); }
}

async function saveServo(action) {
    if (!confirm(t(action === "saveclosed" ? "saveClosedConfirm" : "saveOpenConfirm"))) return;
    try {
        await servo({ action });
        message("cover-msg", t("saved"));
    } catch (e) {
        message("cover-msg", t("notSaved"), true);
    }
}

// ---------------------------------------------------------------- WiFi

function addNetwork(ssid = "", pass = "") {
    const row = document.createElement("div");
    row.className = "network-row";

    const up = document.createElement("button");
    up.className = "btn-secondary";
    up.style.width = "auto";
    up.textContent = "▲";
    up.title = t("moveUp");
    up.onclick = () => { if (row.previousElementSibling) row.parentNode.insertBefore(row, row.previousElementSibling); };

    const s = document.createElement("input");
    s.type = "text";
    s.className = "net-ssid";
    s.placeholder = t("ssidPlaceholder");
    s.autocomplete = "off";
    s.value = ssid;

    const wrap = document.createElement("div");
    wrap.className = "password-input-container";
    const p = document.createElement("input");
    p.type = "password";
    p.className = "net-pass";
    p.placeholder = t("passwordPlaceholder");
    p.autocomplete = "new-password";
    p.value = pass;
    const eye = document.createElement("button");
    eye.type = "button";
    eye.className = "toggle-password";
    eye.textContent = "👁️";
    eye.onclick = () => {
        const hidden = p.type === "password";
        p.type = hidden ? "text" : "password";
        eye.textContent = hidden ? "🙈" : "👁️";
    };
    wrap.append(p, eye);

    const del = document.createElement("button");
    del.className = "btn-danger";
    del.style.width = "auto";
    del.textContent = t("delete");
    del.onclick = () => row.remove();

    row.append(up, s, wrap, del);
    document.getElementById("networks-container").appendChild(row);
}

// Potencias del ESP32 (wifi_power_t) en cuartos de dBm. El SuperMini C3 falla
// a potencia alta: por defecto 7 dBm en la red y 5 dBm en el AP.
const TX_POWERS = [78, 68, 60, 52, 44, 34, 28, 20, 8];

function fillTxPower(id, value) {
    const sel = document.getElementById(id);
    sel.innerHTML = "";
    let best = TX_POWERS[0];
    TX_POWERS.forEach(q => { if (Math.abs(q - value) < Math.abs(best - value)) best = q; });
    TX_POWERS.forEach(q => {
        const o = document.createElement("option");
        o.value = q;
        o.textContent = (q / 4).toLocaleString(document.documentElement.lang || undefined) + " dBm";
        o.selected = q === best;
        sel.appendChild(o);
    });
}

function showConfig() {
    const wifi = config.wifi || {};
    document.getElementById("wifi_enabled").checked = wifi.enabled !== false;
    document.getElementById("ble_enabled").checked = !config.ble || config.ble.enabled !== false;
    document.getElementById("ap_name").value = wifi.ap_name || "";
    document.getElementById("ap_password").value = wifi.ap_password || "";
    document.getElementById("wifi_timeout").value = wifi.timeout_ms || 1000;
    document.getElementById("wifi_retries").value = wifi.retries || 10;
    fillTxPower("wifi_tx_power", wifi.tx_power ?? 28);
    fillTxPower("wifi_ap_tx_power", wifi.ap_tx_power ?? 20);
    document.getElementById("networks-container").innerHTML = "";
    (wifi.networks || []).forEach(n => addNetwork(n.ssid, n.password));
}

async function saveWifi() {
    const pass = document.getElementById("ap_password").value;
    if (pass.length > 0 && pass.length < 8) { alert(t("apPasswordShort")); return; }
    if (!document.getElementById("wifi_enabled").checked && !confirm(t("wifiOffConfirm"))) return;

    const networks = [];
    document.querySelectorAll("#networks-container .network-row").forEach(row => {
        const ssid = row.querySelector(".net-ssid").value.trim();
        if (ssid) networks.push({ ssid, password: row.querySelector(".net-pass").value });
    });

    const wifi = Object.assign({}, config.wifi || {}, {
        enabled: document.getElementById("wifi_enabled").checked,
        ap_name: document.getElementById("ap_name").value.trim(),
        ap_password: pass,
        timeout_ms: parseInt(document.getElementById("wifi_timeout").value) || 1000,
        retries: parseInt(document.getElementById("wifi_retries").value) || 10,
        tx_power: parseInt(document.getElementById("wifi_tx_power").value) || 28,
        ap_tx_power: parseInt(document.getElementById("wifi_ap_tx_power").value) || 20,
        networks
    });
    const ble = Object.assign({}, config.ble || {}, { enabled: document.getElementById("ble_enabled").checked });

    try {
        const res = await fetch("/api/setup/config", {
            method: "POST",
            headers: { "Content-Type": "application/json" },
            body: JSON.stringify({ wifi, ble })
        });
        if (!res.ok) throw new Error(await res.text());
        await fetch("/api/setup/reboot", { method: "POST" });
        message("status-msg", t("rebooting"));
    } catch (e) {
        message("status-msg", t("saveError") + e.message, true);
    }
}

async function factoryReset() {
    closeModal("reset-modal");
    try {
        await fetch("/api/setup/factoryreset", { method: "POST" });
        message("status-msg", t("rebooting"));
    } catch (e) {
        message("status-msg", e.message, true);
    }
}

async function scanWifi() {
    const list = document.getElementById("scanned-networks-list");
    const title = document.getElementById("wifi-scan-title");
    title.textContent = t("scanning");
    list.innerHTML = '<div class="spinner"></div>';
    openModal("wifi-scan-modal");

    try {
        let nets;
        for (;;) {
            const res = await fetch("/api/setup/wifiscan");
            if (res.status !== 202) { nets = await res.json(); break; }
            await new Promise(r => setTimeout(r, 1500));
        }

        // Una entrada por SSID, la de mejor senal.
        const best = {};
        nets.forEach(n => { if (n.ssid && (!best[n.ssid] || best[n.ssid].rssi < n.rssi)) best[n.ssid] = n; });
        const sorted = Object.values(best).sort((a, b) => b.rssi - a.rssi);

        title.textContent = t("scanned");
        list.innerHTML = "";
        if (sorted.length === 0) { list.textContent = t("noNetworks"); return; }

        sorted.forEach(n => {
            const bars = n.rssi > -60 ? 5 : n.rssi > -70 ? 4 : n.rssi > -80 ? 3 : n.rssi > -90 ? 2 : 1;
            const row = document.createElement("div");
            row.className = "network-row";
            const name = document.createElement("div");
            name.style.flex = "1";
            name.style.textAlign = "left";
            const strong = document.createElement("strong");
            strong.textContent = n.ssid;
            name.append(strong, ` (${t("signal")} ${bars}/5${n.open ? ", " + t("openNetwork") : ""})`);
            const add = document.createElement("button");
            add.className = "btn-primary";
            add.style.width = "auto";
            add.textContent = t("add");
            add.onclick = () => { addNetwork(n.ssid, ""); closeModal("wifi-scan-modal"); };
            row.append(name, add);
            list.appendChild(row);
        });
    } catch (e) {
        title.textContent = t("scanned");
        list.textContent = t("scanError");
    }
}

// ---------------------------------------------------------------- arranque

async function start() {
    await translatePage();

    const jogs = document.getElementById("jog-buttons");
    JOG_STEPS.forEach(d => {
        const b = document.createElement("button");
        b.className = "btn-secondary jog";
        b.style.width = "auto";
        b.textContent = (d > 0 ? "+" : "") + d;
        b.onclick = () => jog(d);
        jogs.appendChild(b);
    });

    try {
        config = await (await fetch("/api/setup/config")).json();
    } catch (e) {
        config = {};
    }
    showConfig();
    await refreshState();
    setInterval(refreshState, 1000);

    const splash = document.getElementById("splash-screen");
    splash.style.opacity = "0";
    setTimeout(() => {
        splash.style.display = "none";
        document.getElementById("navbar").classList.remove("hidden");
        document.getElementById("main-content").classList.remove("hidden");
    }, 600);
}

start();
