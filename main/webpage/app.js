/**
 * Aura Home — ESP32 STR 2026
 * Router de vistas (SPA) + UI glue + comunicacion con firmware.
 *
 * Endpoints EXISTENTES (no romper):
 *   /toogle_led.json /wifiConnect.json /OTAupdate /OTAstatus
 *   /regchange.json /regerase.json /dhtSensor.json /wifiConnectStatus /readreg.json
 *
 * Endpoints NUEVOS requeridos por el PDF (PENDIENTE en http_server.c):
 *   /curtain.json {mode,opening}   /fan.json {mode,speed}
 *   /tempconfig.json {desired,max} /rgb.json {color,brightness,power}
 *   /apconfig.json {ap_ssid,ap_pass}
 */

var seconds = null;
var otaTimerVar = null;
var wifiConnectInterval = null;

var DASH = 502; // circunferencia del anillo SVG (2*pi*80)

$(document).ready(function () {
    startClock();
    startDHTSensorInterval();
    initRouter();
    initSegments();

    $("#connect_wifi").on("click", function () { checkCredentials(); });
});

/* ============================================================
 *   Router de vistas (dock + quick cards)
 * ============================================================ */
function initRouter() {
    $("[data-view]").on("click", function () {
        switchView($(this).data("view"));
    });
}

function switchView(name) {
    $(".view").removeClass("is-active");
    $("#view-" + name).addClass("is-active");
    $(".dock__btn").removeClass("is-active");
    $('.dock__btn[data-view="' + name + '"]').addClass("is-active");
    $(".main").scrollTop(0);
}

/* ============================================================
 *   Toggles segmentados (Auto/Manual, Wi-Fi/Hotspot)
 * ============================================================ */
function initSegments() {
    $(".seg").each(function () {
        var group = $(this).data("seg");
        $(this).find(".seg__btn").on("click", function () {
            $(this).siblings().removeClass("is-active");
            $(this).addClass("is-active");
            showPane(group, $(this).data("mode"));
        });
    });
    showPane("curtain", "manual");
    showPane("fan", "auto");
    showPane("net", "wifi");
}

function showPane(group, mode) {
    var map = {
        curtain: { auto: "curtain-auto", manual: "curtain-manual" },
        fan:     { auto: "fan-auto", manual: "fan-manual" },
        net:     { wifi: "net-wifi", ap: "net-ap" }
    };
    var panes = map[group];
    if (!panes) return;
    for (var k in panes) {
        $('[data-pane="' + panes[k] + '"]').prop("hidden", k !== mode);
    }
}

/* ============================================================
 *   Helpers
 * ============================================================ */
function setRing(id, pct) {
    pct = Math.min(100, Math.max(0, pct));
    $("#" + id).attr("stroke-dashoffset", DASH * (1 - pct / 100));
}

function startClock() {
    function tick() {
        var d = new Date();
        var h = d.getHours(), m = d.getMinutes();
        var ampm = h >= 12 ? "PM" : "AM";
        h = h % 12; if (h === 0) h = 12;
        $("#clock").text(h + ":" + (m < 10 ? "0" : "") + m + " " + ampm);
    }
    tick();
    setInterval(tick, 10000);
}

function postJSON(url, obj) {
    $.ajax({
        url: url, method: "POST", cache: false,
        data: JSON.stringify(obj), contentType: "application/json",
        success: function (r) { console.log(url, r); },
        error: function (xhr) { console.error(url, xhr.responseText); }
    });
}

/* ============================================================
 *   CORTINAS (servo)
 * ============================================================ */
function onCurtainSlide(v) {
    v = parseInt(v, 10);
    $("#curtain_val").text(v + "%");
    var win = document.getElementById("curtain_window");
    if (win) win.style.setProperty("--open", v);     // abre/cierra la cortina visual
    $("#curt_pos").text(Math.round(v * 1.8));        // 0-100% -> 0-180 grados servo
    $("#dash_curtain_num").text(v + "%");
    setRing("dash_curtain_ring", v);
}

function nudgeCurtain(delta) {
    var el = document.getElementById("curtain_slider");
    var v = Math.min(100, Math.max(0, parseInt(el.value, 10) + delta));
    el.value = v;
    onCurtainSlide(v);
}

function applyCurtainManual() {
    postJSON("/curtain.json", {
        mode: "manual",
        opening: document.getElementById("curtain_slider").value,
        timestamp: Date.now()
    });
}

/* ============================================================
 *   VENTILADOR + TEMPERATURA
 * ============================================================ */
function onFanSlide(v) {
    $("#fan_val").text(v + "%");
    $("#dash_fan_pct").text(v + "%");
    $("#dash_fan_bar").css("width", v + "%");
    $("#quick_fan").text(v);
}

function applyFanManual() {
    postJSON("/fan.json", {
        mode: "manual",
        speed: document.getElementById("fan_slider").value,
        timestamp: Date.now()
    });
}

function applyTempConfig() {
    postJSON("/tempconfig.json", {
        mode: "auto",
        desired: document.getElementById("temp_desired").value,
        max: document.getElementById("temp_max").value,
        timestamp: Date.now()
    });
}

/* Control proporcional + alarma (reflejo en UI) */
function updateClimateUI(temp) {
    var desired = parseFloat($("#temp_desired").val());
    var max = parseFloat($("#temp_max").val());
    if (isNaN(desired) || isNaN(max) || max <= desired) return;

    var pct = Math.round(((temp - desired) / (max - desired)) * 100);
    pct = Math.min(100, Math.max(0, pct));
    $("#fan_bar").css("width", pct + "%");
    $("#fan_pct_auto").text(pct + "%");
    $("#dash_fan_bar").css("width", pct + "%");
    $("#dash_fan_pct").text(pct + "%");
    $("#quick_fan").text(pct);

    var alarmOn = temp > max;
    $("#alarm_pill, #alarm_pill_2")
        .toggleClass("is-alarm", alarmOn)
        .text(alarmOn ? "Sobrecalentamiento" : "Normal");
}

/* ============================================================
 *   LUZ RGB
 * ============================================================ */
function onRgbColor(hex) {
    $("#rgb_preview").css({ "background": hex, "color": hex });
    $("#dash_light_dot").css("background", hex);
}

function setRgbPreset(hex) {
    document.getElementById("rgb_color").value = hex;
    onRgbColor(hex);
    $(".scene").removeClass("is-active");
}

function onRgbBrightness(v) {
    $("#rgb_bri_val").text(v + "%");
    $("#dash_bri").text(v + "%");
    $("#dash_bri_bar").css("width", v + "%");
}

function applyRgb() {
    postJSON("/rgb.json", {
        color: document.getElementById("rgb_color").value,
        brightness: document.getElementById("rgb_brightness").value,
        power: document.getElementById("rgb_power").checked ? 1 : 0,
        timestamp: Date.now()
    });
}

/* ============================================================
 *   RED: Soft-AP
 * ============================================================ */
function applyApConfig() {
    var ssid = document.getElementById("ap_ssid").value;
    var pass = document.getElementById("ap_pass").value;
    if (ssid === "" || pass.length < 8) {
        $("#ap_status").html("<span class='rd'>SSID requerido y password de minimo 8 caracteres.</span>");
        return;
    }
    $("#ap_status").html("<span class='gr'>Guardando credenciales del AP...</span>");
    postJSON("/apconfig.json", { ap_ssid: ssid, ap_pass: pass, timestamp: Date.now() });
}

/* ============================================================
 *   OTA (firmware existente)
 * ============================================================ */
function getFileInfo() {
    var file = document.getElementById("selected_file").files[0];
    document.getElementById("file_info").innerHTML = "Archivo: " + file.name + " · " + file.size + " bytes";
}

function updateFirmware() {
    var fileSelect = document.getElementById("selected_file");
    if (fileSelect.files && fileSelect.files.length == 1) {
        var file = fileSelect.files[0];
        var formData = new FormData();
        formData.set("file", file, file.name);
        document.getElementById("ota_update_status").innerHTML = "Subiendo " + file.name + "...";

        var request = new XMLHttpRequest();
        request.upload.addEventListener("progress", updateProgress);
        request.open("POST", "/OTAupdate");
        request.responseType = "blob";
        request.send(formData);
    } else {
        window.alert("Selecciona un archivo primero");
    }
}

function updateProgress(oEvent) {
    if (oEvent.lengthComputable) {
        var pct = Math.round((oEvent.loaded / oEvent.total) * 100);
        $("#ota_bar").css("width", pct + "%");
        getUpdateStatus();
    } else {
        window.alert("Tamano total desconocido");
    }
}

function getUpdateStatus() {
    var xhr = new XMLHttpRequest();
    xhr.open("POST", "/OTAstatus", false);
    xhr.send("ota_update_status");
    if (xhr.readyState == 4 && xhr.status == 200) {
        var response = JSON.parse(xhr.responseText);
        document.getElementById("latest_firmware").innerHTML = response.compile_date + " · " + response.compile_time;
        if (response.ota_update_status == 1) { seconds = 10; otaRebootTimer(); }
        else if (response.ota_update_status == -1) { document.getElementById("ota_update_status").innerHTML = "!!! Error de subida !!!"; }
    }
}

function otaRebootTimer() {
    document.getElementById("ota_update_status").innerHTML = "Actualizacion completa. Reiniciando en: " + seconds;
    if (--seconds == 0) { clearTimeout(otaTimerVar); window.location.reload(); }
    else { otaTimerVar = setTimeout(otaRebootTimer, 1000); }
}

/* ============================================================
 *   Sensor de temperatura (firmware existente)
 * ============================================================ */
function getDHTSensorValues() {
    $.getJSON("/dhtSensor.json", function (data) {
        var temp = parseFloat(data["temp"]);
        $("#temperature_reading, #dash_temp, #quick_temp").text(data["temp"]);
        setRing("temp_ring", (temp / 60) * 100);
        updateClimateUI(temp);
    });
}

function startDHTSensorInterval() { setInterval(getDHTSensorValues, 5000); }

/* ============================================================
 *   WiFi (firmware existente)
 * ============================================================ */
function stopWifiConnectStatusInterval() {
    if (wifiConnectInterval != null) { clearInterval(wifiConnectInterval); wifiConnectInterval = null; }
}

function getWifiConnectStatus() {
    var xhr = new XMLHttpRequest();
    xhr.open("POST", "/wifiConnectStatus", false);
    xhr.send("wifi_connect_status");
    if (xhr.readyState == 4 && xhr.status == 200) {
        var response = JSON.parse(xhr.responseText);
        document.getElementById("wifi_connect_status").innerHTML = "Conectando...";
        if (response.wifi_connect_status == 2) {
            document.getElementById("wifi_connect_status").innerHTML = "<span class='rd'>Fallo la conexion. Revisa las credenciales.</span>";
            stopWifiConnectStatusInterval();
        } else if (response.wifi_connect_status == 3) {
            document.getElementById("wifi_connect_status").innerHTML = "<span class='gr'>Conexion exitosa!</span>";
            $("#conn_label").text("Wi-Fi");
            $("#dash_net_status").text("Conectado");
            stopWifiConnectStatusInterval();
        }
    }
}

function startWifiConnectStatusInterval() { wifiConnectInterval = setInterval(getWifiConnectStatus, 2800); }

function connectWifi() {
    postJSON("/wifiConnect.json", {
        selectedSSID: $("#connect_ssid").val(),
        pwd: $("#connect_pass").val(),
        timestamp: Date.now()
    });
    startWifiConnectStatusInterval();
}

function checkCredentials() {
    var errorList = "";
    var ok = true;
    if ($("#connect_ssid").val() == "") { errorList += "<span class='rd'>El SSID no puede estar vacio.</span>"; ok = false; }
    if ($("#connect_pass").val() == "") { errorList += "<span class='rd'>El password no puede estar vacio.</span>"; ok = false; }
    if (!ok) { $("#wifi_connect_credentials_errors").html(errorList); }
    else { $("#wifi_connect_credentials_errors").html(""); connectWifi(); }
}

function showPassword() {
    var x = document.getElementById("connect_pass");
    x.type = x.type === "password" ? "text" : "password";
}

/* ============================================================
 *   Registros / agenda (firmware existente)
 * ============================================================ */
/* Convierte el string crudo "HHMMdddddddOOO" en algo legible: "12:30 · 100% · L M" */
function fmtReg(s) {
    if (!s || s.length < 11 || s.substr(0, 2) === "99") return "--";
    var hh = s.substr(0, 2), mm = s.substr(2, 2);
    var flags = s.substr(4, 7);
    var names = ["L", "M", "X", "J", "V", "S", "D"]; // lun..dom
    var d = [];
    for (var k = 0; k < 7; k++) if (flags[k] === "1") d.push(names[k]);
    var op = s.length >= 14 ? parseInt(s.substr(11, 3), 10) : NaN;
    var txt = hh + ":" + mm;
    if (!isNaN(op)) txt += " · " + op + "%";
    if (d.length) txt += " · " + d.join(" ");
    return txt;
}

function getregValues() {
    $.getJSON("/readreg.json", function (data) {
        for (var i = 1; i <= 10; i++) {
            if (data["reg" + i] !== undefined) $("#reg_" + i).text(fmtReg(data["reg" + i]));
        }
    });
}

function send_register() {
    var selectedDays = [];
    ["mon", "tue", "wed", "thu", "fri", "sat", "sun"].forEach(function (d) {
        selectedDays.push($("#day_" + d).prop("checked") ? "1" : "0");
    });
    postJSON("/regchange.json", {
        selectedNumber: $("#selectNumber").val(),
        hours: $("#hours").val(),
        minutes: $("#minutes").val(),
        opening: $("#opening").val(),
        selectedDays: selectedDays,
        timestamp: Date.now()
    });
}

function erase_register() {
    postJSON("/regerase.json", { selectedNumber: $("#selectNumber").val(), timestamp: Date.now() });
}

function toogle_led() {
    $.ajax({ url: "/toogle_led.json", method: "POST", cache: false });
}
