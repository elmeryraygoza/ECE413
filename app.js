// Replace with your deployed HTTPS AWS API Gateway base URL
const API_BASE_URL = "https://your-api-id.execute-api.us-east-1.amazonaws.com/prod";

// Set to false once connected to your live AWS API Gateway endpoints
const USE_MOCK_DATA = true;

// Unique device IDs matching your two nRF52840 nodes
const DEVICES = {
  sensor1: "nrf52840-node-1",
  sensor2: "nrf52840-node-2"
};

// Local mock state so you can test the UI immediately before AWS is wired up
let mockState = {
  [DEVICES.sensor1]: {
    deviceId: DEVICES.sensor1,
    temperature: 23.4,
    humidity: 44.2,
    mode: "auto",
    outputState: "good", // Reported LED state from device: "good" | "bad" | "terrible"
    thresholds: { good: 24.0, bad: 28.0, terrible: 32.0 },
    updatedAt: new Date().toLocaleTimeString()
  },
  [DEVICES.sensor2]: {
    deviceId: DEVICES.sensor2,
    temperature: 26.1,
    humidity: 51.8,
    mode: "auto",
    outputState: "bad",
    thresholds: { good: 24.0, bad: 28.0, terrible: 32.0 },
    updatedAt: new Date().toLocaleTimeString()
  }
};

function showFeedback(message, type = "success") {
  const banner = document.getElementById("feedbackBanner");
  banner.textContent = message;
  banner.className = `banner ${type}`;
  setTimeout(() => {
    banner.classList.add("hidden");
  }, 4500);
}

/**
 * Evaluates stage label from reported LED state (never assumed from thresholds alone,
 * satisfying the requirement to display the device's reported state).
 */
function renderSensorCard(prefix, data) {
  document.getElementById(`${prefix}-temp`).textContent = `${Number(data.temperature).toFixed(1)} °C`;
  document.getElementById(`${prefix}-hum`).textContent = `${Number(data.humidity).toFixed(1)} %`;
  document.getElementById(`${prefix}-mode`).textContent = data.mode.toUpperCase();
  document.getElementById(`${prefix}-reported-led`).textContent = data.outputState.toUpperCase();
  document.getElementById(`${prefix}-updated`).textContent = data.updatedAt;

  // Update LED badge styling based on reported outputState
  const badge = document.getElementById(`${prefix}-stage-badge`);
  const stageText = document.getElementById(`${prefix}-stage-text`);
  badge.className = `stage-badge stage-${data.outputState.toLowerCase()}`;
  stageText.textContent = data.outputState.toUpperCase();

  // Populate threshold inputs if currently empty so user sees active values
  const goodInput = document.getElementById(`${prefix}-good`);
  const badInput = document.getElementById(`${prefix}-bad`);
  const terribleInput = document.getElementById(`${prefix}-terrible`);
  if (!goodInput.value && data.thresholds) goodInput.value = data.thresholds.good;
  if (!badInput.value && data.thresholds) badInput.value = data.thresholds.bad;
  if (!terribleInput.value && data.thresholds) terribleInput.value = data.thresholds.terrible;
}

/**
 * Calculates and displays |Sensor 1 - Sensor 2| temperature and humidity differences
 */
function renderBalanceComparison(s1, s2) {
  if (!s1 || !s2) return;

  const tempDiff = Math.abs(Number(s1.temperature) - Number(s2.temperature)).toFixed(1);
  const humDiff = Math.abs(Number(s1.humidity) - Number(s2.humidity)).toFixed(1);

  document.getElementById("diff-temp").textContent = `${tempDiff} °C`;
  document.getElementById("diff-hum").textContent = `${humDiff} %`;

  const warmerZone = s1.temperature > s2.temperature ? "Zone A (Sensor 1)" : "Zone B (Sensor 2)";
  document.getElementById("balance-summary").textContent =
    Number(tempDiff) === 0
      ? "Both zones are currently at the exact same temperature."
      : `${warmerZone} is warmer by ${tempDiff} °C, with a ${humDiff}% relative humidity spread.`;
}

/**
 * Fetches latest telemetry and reported states for both nodes from AWS API Gateway
 */
async function fetchNodeData() {
  try {
    if (USE_MOCK_DATA) {
      renderSensorCard("s1", mockState[DEVICES.sensor1]);
      renderSensorCard("s2", mockState[DEVICES.sensor2]);
      renderBalanceComparison(mockState[DEVICES.sensor1], mockState[DEVICES.sensor2]);
      return;
    }

    const token = localStorage.getItem("authToken");
    const response = await fetch(`${API_BASE_URL}/nodes`, {
      headers: { Authorization: `Bearer ${token}` }
    });

    if (!response.ok) {
      throw new Error(`Server returned HTTP ${response.status}`);
    }

    const payload = await response.json();
    const s1 = payload.devices.find(d => d.deviceId === DEVICES.sensor1);
    const s2 = payload.devices.find(d => d.deviceId === DEVICES.sensor2);

    if (s1) renderSensorCard("s1", s1);
    if (s2) renderSensorCard("s2", s2);
    renderBalanceComparison(s1, s2);
  } catch (err) {
    showFeedback(`Unable to retrieve sensor data: ${err.message}`, "error");
  }
}

/**
 * Sends updated thresholds and mode/manual command for a specific node
 */
async function updateSensorSettings(prefix, deviceId) {
  const good = parseFloat(document.getElementById(`${prefix}-good`).value);
  const bad = parseFloat(document.getElementById(`${prefix}-bad`).value);
  const terrible = parseFloat(document.getElementById(`${prefix}-terrible`).value);
  const mode = document.getElementById(`${prefix}-mode-select`).value;
  const manualLed = document.getElementById(`${prefix}-manual-led`).value;

  if (isNaN(good) || isNaN(bad) || isNaN(terrible)) {
    showFeedback("Please enter valid numbers for Good, Bad, and Terrible thresholds.", "error");
    return;
  }

  if (!(good < bad && bad < terrible)) {
    showFeedback("Thresholds must increase in order: Good < Bad < Terrible.", "error");
    return;
  }

  const commandBody = {
    deviceId,
    mode,
    manualOutput: mode === "manual" ? manualLed : null,
    thresholds: { good, bad, terrible }
  };

  try {
    if (USE_MOCK_DATA) {
      // Simulate command delivery; reported state updates after device acknowledges
      mockState[deviceId].thresholds = { good, bad, terrible };
      mockState[deviceId].mode = mode;
      if (mode === "manual") {
        mockState[deviceId].outputState = manualLed;
      } else {
        const t = mockState[deviceId].temperature;
        mockState[deviceId].outputState = t <= good ? "good" : t <= bad ? "bad" : "terrible";
      }
      mockState[deviceId].updatedAt = new Date().toLocaleTimeString();
      await fetchNodeData();
      showFeedback(`Command sent to ${deviceId}. Awaiting/showing reported state.`);
      return;
    }

    const token = localStorage.getItem("authToken");
    const response = await fetch(`${API_BASE_URL}/nodes/${deviceId}/command`, {
      method: "POST",
      headers: {
        "Content-Type": "application/json",
        Authorization: `Bearer ${token}`
      },
      body: JSON.stringify(commandBody)
    });

    if (!response.ok) {
      throw new Error(`Command rejected (HTTP ${response.status})`);
    }

    showFeedback(`Command sent to ${deviceId}. Waiting for device reported state...`);
    // Poll shortly after so UI reflects the actual reported state from DynamoDB
    setTimeout(fetchNodeData, 1500);
  } catch (err) {
    showFeedback(`Failed to send command to ${deviceId}: ${err.message}`, "error");
  }
}

// Enable/disable manual LED selector based on mode dropdown
["s1", "s2"].forEach(prefix => {
  const modeSelect = document.getElementById(`${prefix}-mode-select`);
  const manualSelect = document.getElementById(`${prefix}-manual-led`);
  modeSelect.addEventListener("change", () => {
    manualSelect.disabled = modeSelect.value !== "manual";
  });
});

// Wire up the 2 update buttons
document.getElementById("form-sensor-1").addEventListener("submit", e => {
  e.preventDefault();
  updateSensorSettings("s1", DEVICES.sensor1);
});

document.getElementById("form-sensor-2").addEventListener("submit", e => {
  e.preventDefault();
  updateSensorSettings("s2", DEVICES.sensor2);
});

// Initial load + poll every 3 seconds for real-time updates
fetchNodeData();
setInterval(fetchNodeData, 3000);
