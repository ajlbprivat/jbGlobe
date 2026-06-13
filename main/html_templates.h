#pragma once


const char html_content_setup[] = R"rawliteral(
<!DOCTYPE html>
<html lang="de">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">  <!-- render mobile with real device width -->
<title>Setup</title>

<style>

html, body {
  font-family: Arial;
  background: #f0f0f0;
}

.page-wrap {
  display: flex;
  justify-content: center;
  padding: 24px;
}

.form-card {
  width: 100%;
  max-width: 480px;
  background: #fff;
  border-radius: 12px;
  box-shadow: 0 6px 18px rgba(0,0,0,.08);
  padding: 20px 18px;
  box-sizing: border-box;
  position: relative;
  font-size: 14px;
}

.form-header {
  display: flex;
  align-items: flex-start;
  justify-content: space-between;
}

.advanced-toggle {
  display: inline-flex;
  align-items: center;
  cursor: pointer;
}

.vstack {
  display: flex;
  flex-direction: column;
  gap: 12px;
}

#infoDiv {
  background: #e8f3ff;
  border: 1px solid #cfe4ff;
  padding: 10px;
  border-radius: 8px;
}

#infoDiv .info-label {
  font-weight: 600;
  font-size: 13px;
  color: #1a4f80;
}

#infoDiv p {
  margin: 4px 0;
}

label {
  display: block;
  line-height: 1.25;
}

label > input[type="radio"],
label > input[type="checkbox"] {
  margin-right: 8px;
}

input[type="text"],
input[type="number"],
textarea,
select {
  width: 100%;  /* make fields fill space */
  box-sizing: border-box;
  padding: 10px 12px;
  border-radius: 8px;
  border: 1px solid #d6dbe6;
  font-size: 15px;
  outline: none;
  transition: box-shadow .12s;
}

input[type="text"]:focus,
input[type="number"]:focus {
  box-shadow: 0 6px 18px rgba(18,52,86,0.06);
  border-color: #aeb8c8;
}

.form-actions {
  display: flex;
  gap: 12px;  /* space buttons */
  justify-content: flex-end;
  flex-wrap: wrap;  /* buttons can stack if to little space */
}

button {
  padding: 10px 16px;
  font-size: 15px;
  border-radius: 10px;
  border: 0;
  cursor: pointer;
  min-width: 110px;
}

#saveButton {
  background: #2f9e44;
  color: #fff;
}

#cancelButton {
  background: #e03b3b;
  color: #fff;
}
</style>

</head>
<body>

<div class="page-wrap">
  <div class="form-card vstack">
    <div class="form-header">
      <div>
        <a href="/reset" class="advanced" onclick="if (confirm('Bist du sicher, dass du das Gerät auf die Werkeinstellungen zurücksetzen möchtest? Alle gespeicherten Daten werden gelöscht.')) location.href='/reset';">Auf Werkeinstellungen zurücksetzen</a>
      </div>
      <label class="advanced-toggle"><input type="checkbox" id="advancedCheck" name="advanced" value="1" autocomplete="off" checked> Erweitert</label>
    </div>

    <form id="configForm" class="vstack" autocomplete="off" action="/save" method="POST">

      <div id="infoDiv">
        <div class="info-label">Das Gerät wurde im Setup-Modus gestartet aus folgendem Grund:</div>
        <p id="errorField" name="error"></p>
      </div>

      <label class="advanced">Touch Basiswert (0 = kallibrieren):
        <input type="number" step="1" id="fieldTouchBase" name="touch_base"></label>
      <label class="advanced">Touch Schwellenwert (0 = zurücksetzen):
        <input type="number" step="1" id="fieldTouchThresh" name="touch_thresh"></label>

      <label>Protokoll:
        <div class="protocol-group">
      <label><input type="radio" name="mode" value="1" required>
        MQTT (via Internet, empfohlen)</label>
      <label><input type="radio" name="mode" value="2" required>
        ESP-NOW (Direkte Funkverbindung)</label>
      </div></label>

      <div id="mqttFields" class="vstack">
        <label>WLAN Name (SSID):
          <input type="text" id="fieldWifiSsid" name="wifi_ssid"></label>
        <label>WLAN Passwort:
          <input type="text" id="fieldWifiPass" name="wifi_pass"></label>
        <label class="advanced">MQTT Server:
          <input type="text" id="fieldMqttServer" name="mqtt_server"></label>
        <label class="advanced">MQTT Port:
          <input type="number" step="1" id="fieldMqttPort" name="mqtt_port"></label>
        <label class="advanced">MQTT Username:
          <input type="text" id="fieldMqttUser" name="user"></label>
        <label class="advanced">MQTT Passwort:
          <input type="text" id="fieldMqttPass" name="mqtt_pass"></label>
        <label class="advanced">Rolle (unterscheidet Geräte, nicht gleich wählen!):
          <label><input type="radio" name="role" value="A" required> A</label>
          <label><input type="radio" name="role" value="B" required> B</label></label>
      </div>

      <div id="espnowFields" class="vstack">
        <label class="advanced">Pair-ID (frei wählbar, für beide gleich):
        <input type="text" id="fieldEspnowUser" name="user"></label>
      </div>

      <div class="form-actions">
        <button id="saveButton" type="submit">Speichern</button>
        <button id="cancelButton" type="button" onclick="location.href='/cancel'">Abbrechen</button>
      </div>

    </form>
  </div>
</div>

<script>
const modeRadios = document.querySelectorAll('input[name="mode"]');
const mqttFields = document.getElementById('mqttFields');
const espnowFields = document.getElementById('espnowFields');
const advancedCheck = document.getElementById('advancedCheck');
const advancedElements = document.querySelectorAll('.advanced');
const infoDiv = document.getElementById('infoDiv');
const errorField = document.getElementById('errorField');

const urlParams = new URLSearchParams(window.location.search);

function activate(div) {
  div.style.display = '';
  div.querySelectorAll('input').forEach(el => {
    el.disabled = false;  // include when sending
      el.required = true;   // can not press submit button without filled
    });
}

function deactivate(div) {
  div.style.display = 'none';
    div.querySelectorAll('input').forEach(el => {
      el.disabled = true;
      el.required = false;
    });
}

function updateVisibility() {
  const selected = document.querySelector('input[name="mode"]:checked');
  const advanced = advancedCheck.checked;
  if (!selected) {
    // nothing selected yet
    deactivate(mqttFields);
    deactivate(espnowFields);
  }

  else if (selected.value === '1') {
    activate(mqttFields);
    deactivate(espnowFields);
  }

  else {
    activate(espnowFields);
    deactivate(mqttFields);
  }
}

function toggleAdvanced() {
  advancedElements.forEach(el => {
    el.style.display = advancedCheck.checked ? '' : 'none';
  })
}

modeRadios.forEach(r => r.addEventListener('change', updateVisibility));
advancedCheck.addEventListener('change', toggleAdvanced);

// prefill fields with URL params
for (const [key, value] of urlParams.entries()) {
  const elements = document.getElementsByName(key);
  elements.forEach(el => {
    if (el.type === 'radio') {
      el.checked = el.value === value;  // radio buttons
    }
    else if ('value' in el) {
      el.value = value;  // inputs
    }
    else {
      el.textContent = value; // <p>, <div>, etc.
    }
  });
}

// if no Info in Info-Field -> hide
if (errorField.textContent === '') {
  infoDiv.style.display = 'none';
}

// check if every advanced field is in url params -> then deactivate advanced display mode
let foundAllAdvanced = true;
advancedElements.forEach(label => {
  const inputs = label.querySelectorAll('input');
  inputs.forEach(input => {
    if (!urlParams.has(input.name)) {
      foundAllAdvanced = false;
    }
  });
});

if (foundAllAdvanced) {
  advancedCheck.checked = false;
  toggleAdvanced();
}

updateVisibility();
</script>

</body>
</html>

)rawliteral";


const char html_content_saved[] = R"rawliteral(
<!DOCTYPE html>
<html lang="de">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">  <!-- render mobile with real device width -->
<title>Saved</title>

<style>

html, body {
  font-family: Arial;
  background: #f0f0f0;
}

.page-wrap {
  display: flex;
  justify-content: center;
  padding: 24px;
}

.form-card {
  display: flex;
  flex-direction: column;
  gap: 12px;
  width: 100%;
  max-width: 480px;
  background: #fff;
  border-radius: 12px;
  box-shadow: 0 6px 18px rgba(0,0,0,.08);
  padding: 20px 18px;
  box-sizing: border-box;
  position: relative;
  font-size: 14px;
}

.middle-container {
  display: flex;
  justify-content: center;
}

#state {
  color: #2f9e44;
  font-size: 30px;
  font-weight: 600;
  padding: 10px 16px;
  border-radius: 10px;
}

#info2 {
  font-weight: 600;
}

</style>
</head>

<body>
  <div class="page-wrap">
    <div class="form-card">
      <div class="middle-container">
        <div id="state">
          GESPEICHERT
        </div>
      </div>
      <div id="info1">
        Das Gerät startet jetzt neu. Danach versucht es auf Basis der zuvor gewählten Einstellungen eine Verbindung aufzubauen. Sollte das fehlschlagen, blinkt es wieder blau und du kannst den Setup Prozess erneut durchlaufen.
      </div>
      <div id="info2">
        Du kannst jetzt das Fenster schließen und die WLAN-Verbindung trennen (falls noch nicht geschehen).
      </div>
    </div>
  </div>
</body>
</html>
)rawliteral";

const char html_content_cancelled[] = R"rawliteral(
<!DOCTYPE html>
<html lang="de">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">  <!-- render mobile with real device width -->
<title>Cancelled</title>

<style>

html, body {
  font-family: Arial;
  background: #f0f0f0;
}

.page-wrap {
  display: flex;
  justify-content: center;
  padding: 24px;
}

.form-card {
  display: flex;
  flex-direction: column;
  gap: 12px;
  width: 100%;
  max-width: 480px;
  background: #fff;
  border-radius: 12px;
  box-shadow: 0 6px 18px rgba(0,0,0,.08);
  padding: 20px 18px;
  box-sizing: border-box;
  position: relative;
  font-size: 14px;
}

.middle-container {
  display: flex;
  justify-content: center;
}

#state {
  color: #e03b3b;
  font-size: 30px;
  font-weight: 600;
  padding: 10px 16px;
  border-radius: 10px;
}

#info2 {
  font-weight: 600;
}

</style>
</head>

<body>
  <div class="page-wrap">
    <div class="form-card">
      <div class="middle-container">
        <div id="state">
          ABGEBROCHEN
        </div>
      </div>
      <div id="info1">
        Das Gerät startet jetzt neu. Danach versucht es auf Basis vorheriger Einstellungen eine Verbindung aufzubauen. Wenn keine Einstellungen vorhanden sind oder die Verbindung fehlschlägt, blinkt es wieder blau und du kannst den Setup Prozess erneut durchlaufen.
      </div>
      <div id="info2">
        Du kannst jetzt das Fenster schließen und die WLAN-Verbindung trennen (falls noch nicht geschehen).
      </div>
    </div>
  </div>
</body>
</html>
)rawliteral";


const char html_content_failed[] = R"rawliteral(
<!DOCTYPE html>
<html lang="de">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">  <!-- render mobile with real device width -->
<title>Failed</title>

<style>

html, body {
  font-family: Arial;
  background: #f0f0f0;
}

.page-wrap {
  display: flex;
  justify-content: center;
  padding: 24px;
}

.form-card {
  display: flex;
  flex-direction: column;
  gap: 12px;
  width: 100%;
  max-width: 480px;
  background: #fff;
  border-radius: 12px;
  box-shadow: 0 6px 18px rgba(0,0,0,.08);
  padding: 20px 18px;
  box-sizing: border-box;
  position: relative;
  font-size: 14px;
}

.middle-container {
  display: flex;
  justify-content: center;
}

#state {
  color: #e03b3b;
  font-size: 30px;
  font-weight: 600;
  padding: 10px 16px;
  border-radius: 10px;
}

#info2 {
  font-weight: 600;
}

</style>
</head>

<body>
  <div class="page-wrap">
    <div class="form-card">
      <div class="middle-container">
        <div id="state">
          ERROR
        </div>
      </div>
      <div id="info1">
        Diese Konfiguration konnte nicht gespeichert werden. Das Gerät startet jetzt neu. Danach versucht es auf Basis vorheriger Einstellungen eine Verbindung aufzubauen. Wenn keine Einstellungen vorhanden sind oder die Verbindung fehlschlägt, blinkt es wieder blau und du kannst den Setup Prozess erneut durchlaufen.
      </div>
      <div id="info2">
        Du kannst jetzt das Fenster schließen und die WLAN-Verbindung trennen (falls noch nicht geschehen).
      </div>
    </div>
  </div>
</body>
</html>
)rawliteral";


const char html_content_reset[] = R"rawliteral(
<!DOCTYPE html>
<html lang="de">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">  <!-- render mobile with real device width -->
<title>Cancelled</title>

<style>

html, body {
  font-family: Arial;
  background: #f0f0f0;
}

.page-wrap {
  display: flex;
  justify-content: center;
  padding: 24px;
}

.form-card {
  display: flex;
  flex-direction: column;
  gap: 12px;
  width: 100%;
  max-width: 480px;
  background: #fff;
  border-radius: 12px;
  box-shadow: 0 6px 18px rgba(0,0,0,.08);
  padding: 20px 18px;
  box-sizing: border-box;
  position: relative;
  font-size: 14px;
}

.middle-container {
  display: flex;
  justify-content: center;
}

#state {
  color: #2f9e44;
  font-size: 30px;
  font-weight: 600;
  padding: 10px 16px;
  border-radius: 10px;
}

#info2 {
  font-weight: 600;
}

</style>
</head>

<body>
  <div class="page-wrap">
    <div class="form-card">
      <div class="middle-container">
        <div id="state">
          RESET AUSGEFÜHRT
        </div>
      </div>
      <div id="info1">
        Alle gespeicherten Daten wurden gelöscht. Das Gerät ist nun in dem Zustand, wie du es aus der Verpackung genommen hast. Mit normalen Methoden sollten Daten (wie das WLAN Passwort) nicht wiederherzustellen sein. Das Gerät startet jetzt neu und befindet sich danach im Setup Modus.
      </div>
      <div id="info2">
        Du kannst jetzt das Fenster schließen und die WLAN-Verbindung trennen (falls noch nicht geschehen).
      </div>
    </div>
  </div>
</body>
</html>
)rawliteral";
