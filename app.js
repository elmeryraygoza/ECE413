// Replace with your deployed HTTPS AWS API Gateway base URL
const API_BASE_URL = "https://your-api-id.execute-api.us-east-1.amazonaws.com/prod";

// Set to false once connected to your live AWS API Gateway endpoints
const USE_MOCK_DATA = true;

// Unique device IDs matching your two nRF52840 nodes
const DEVICES = {
  sensor1: "nrf52840-node-1",
  sensor2: "nrf52840-node-2"
};

const USERS_STORAGE_KEY = "climateBalanceUsers";
let pollTimer = null;

// Local mock state so you can test login & dashboard immediately before AWS is wired up
let mockState = {
  [DEVICES.sensor1]: {
    deviceId: DEVICES.sensor1,
    temperature: 23.4,
    humidity: 44.2,
    mode: "auto",
    outputState: "good",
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
  clearTimeout(showFeedback._timer);
  showFeedback._timer = setTimeout(() => {
    banner.classList.add("hidden");
  }, 4500);
}

function getRegisteredUsers() {
  try {
    const raw = localStorage.getItem(USERS_STORAGE_KEY);
    return raw ? JSON.parse(raw) : [];
  } catch {
    return [];
  }
}

function saveRegisteredUsers(users) {
  localStorage.setItem(USERS_STORAGE_KEY, JSON.stringify(users));
}

async function hashPassword(password) {
  const data = new TextEncoder().encode(password);
  const hashBuffer = await crypto.subtle.digest("SHA-256", data);
  return Array.from(new Uint8Array(hashBuffer))
    .map(b => b.toString(16).padStart(2, "0"))
    .join("");
}

function getAuthSession() {
  const token = localStorage.getItem("authToken");
  const user = localStorage.getItem("authUser");
  return token ? { token, user: user || "Authenticated User" } : null;
}

function setAuthSession(token, user) {
  localStorage.setItem("authToken", token);
  localStorage.setItem("authUser", user);
  updateAuthUI();
}

function clearAuthSession() {
  localStorage.removeItem("authToken");
  localStorage.removeItem("authUser");
  if (pollTimer) {
    clearInterval(pollTimer);
    pollTimer = null;
  }
  updateAuthUI();
}

function updateAuthUI() {
  const session = getAuthSession();
  const authSection = document.getElementById("authSection");
  const dashboard = document.getElementById("dashboard");
  const authBtn = document.getElementById("authBtn");
  const userBadge = document.getElementById("userBadge");

  if (session) {
    authSection.classList.add("hidden");
    dashboard.classList.remove("hidden");
    authBtn.textContent = "Log Out";
    userBadge.textContent = session.user;
    userBadge.classList.remove("hidden");

    fetchNodeData();
    if (!pollTimer) {
      pollTimer = setInterval(fetchNodeData, 3000);
    }
  } else {
    dashboard.classList.add("hidden");
    authSection.classList.remove("hidden");
    authBtn.textContent = "Log In";
    userBadge.textContent = "";
    userBadge.classList.add("hidden");
  }
}

function switchAuthTab(mode) {
  const tabLogin = document.getElementById("tab-login");
  const tabRegister = document.getElementById("tab-register");
  const loginForm = document.getElementById("loginForm");
  const registerForm = document.getElementById("registerForm");

  if (mode === "register") {
    tabRegister.classList.add("active");
    tabLogin.classList.remove("active");
    registerForm.classList.remove("hidden");
    loginForm.classList.add("hidden");
  } else {
    tabLogin.classList.add("active");
    tabRegister.classList.remove("active");
    loginForm.classList.remove("hidden");
    registerForm.classList.add("hidden");
  }
}

async function handleLogin(e) {
  e.preventDefault();
  const identifier = document.getElementById("loginEmail").value.trim().toLowerCase();
  const password = document.getElementById("loginPassword").value;

  if (!identifier || !password) {
    showFeedback("Please enter both your email/username and password.", "error");
    return;
  }

  try {
    if (USE_MOCK_DATA) {
      const users = getRegisteredUsers();
      const passwordHash = await hashPassword(password);
      const matchedUser = users.find(
        u => u.email === identifier && u.passwordHash === passwordHash
      );

      if (!matchedUser) {
        clearAuthSession();
        showFeedback("Invalid username/email or password. Create an account first if you haven't registered.", "error");
        return;
      }

      setAuthSession(`mock-token-${btoa(matchedUser.email)}`, matchedUser.name || matchedUser.email);
      document.getElementById("loginForm").reset();
      showFeedback(`Logged in as ${matchedUser.name || matchedUser.email}.`);
      return;
    }

    const response = await fetch(`${API_BASE_URL}/auth/login`, {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ email: identifier, password })
    });

    const data = await response.json().catch(() => ({}));
    if (!response.ok || !data.token) {
      clearAuthSession();
      throw new Error(data.message || "Invalid credentials.");
    }

    setAuthSession(data.token, data.user || identifier);
    document.getElementById("loginForm").reset();
    showFeedback(`Welcome back, ${data.user || identifier}!`);
  } catch (err) {
    showFeedback(`Unable to log in: ${err.message}`, "error");
  }
}

async function handleRegister(e) {
  e.preventDefault();
  const name = document.getElementById("regName").value.trim();
  const email = document.getElementById("regEmail").value.trim().toLowerCase();
  const password = document.getElementById("regPassword").value;

  if (!name || !email || password.length < 6) {
    showFeedback("Please complete all fields (password must be at least 6 characters).", "error");
    return;
  }

  try {
    if (USE_MOCK_DATA) {
      const users = getRegisteredUsers();
      const alreadyExists = users.some(u => u.email === email);

      if (alreadyExists) {
        showFeedback("An account with that email/username already exists. Please log in.", "error");
        return;
      }

      const passwordHash = await hashPassword(password);
      users.push({ name, email, passwordHash });
      saveRegisteredUsers(users);

      document.getElementById("registerForm").reset();
      switchAuthTab("login");
      document.getElementById("loginEmail").value = email;
      showFeedback(`Account created for ${email}. Please log in to continue.`);
      return;
    }

    const response = await fetch(`${API_BASE_URL}/auth/register`, {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ name, email, password })
    });

    const data = await response.json().catch(() => ({}));
    if (!response.ok) {
      throw new Error(data.message || `Registration failed (HTTP ${response.status})`);
    }

    document.getElementById("registerForm").reset();
    switchAuthTab("login");
    document.getElementById("loginEmail").value = email;
    showFeedback("Account created! Please log in with your credentials.");
  } catch (err) {
    showFeedback(`Registration error: ${err.message}`, "error");
  }
}

function renderSensorCard(prefix, data) {
  document.getElementById(`${prefix}-temp`).textContent = `${Number(data.temperature).toFixed(1)} °C`;
  document.getElementById(`${prefix}-hum`).textContent = `${Number(data.humidity).toFixed(1)} %`;
  document.getElementById(`${prefix}-mode`).textContent = data.mode.toUpperCase();
  document.getElementById(`${prefix}-reported-led`).textContent = data.outputState.toUpperCase();
  document.getElementById(`${prefix}-updated`).textContent = data.updatedAt;

  const badge = document.getElementById(`${prefix}-stage-badge`);
  const stageText = document.getElementById(`${prefix}-stage-text`);
  badge.className = `stage-badge stage-${data.outputState.toLowerCase()}`;
  stageText.textContent = data.outputState.toUpperCase();

  const goodInput = document.getElementById(`${prefix}-good`);
  const badInput = document.getElementById(`${prefix}-bad`);
  const terribleInput = document.getElementById(`${prefix}-terrible`);
  if (!goodInput.value && data.thresholds) goodInput.value = data.thresholds.good;
  if (!badInput.value && data.thresholds) badInput.value = data.thresholds.bad;
  if (!terribleInput.value && data.thresholds) terribleInput.value = data.thresholds.terrible;
}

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

async function fetchNodeData() {
  const session = getAuthSession();
  if (!session) return;

  try {
    if (USE_MOCK_DATA) {
      renderSensorCard("s1", mockState[DEVICES.sensor1]);
      renderSensorCard("s2", mockState[DEVICES.sensor2]);
      renderBalanceComparison(mockState[DEVICES.sensor1], mockState[DEVICES.sensor2]);
      return;
    }

    const response = await fetch(`${API_BASE_URL}/nodes`, {
      headers: { Authorization: `Bearer ${session.token}` }
    });

    if (response.status === 401 || response.status === 403) {
      clearAuthSession();
      showFeedback("Session expired or unauthorized. Please log in again.", "error");
      return;
    }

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

async function updateSensorSettings(prefix, deviceId) {
  const session = getAuthSession();
  if (!session) {
    showFeedback("You must be logged in to update thresholds or send commands.", "error");
    return;
  }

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

    const response = await fetch(`${API_BASE_URL}/nodes/${deviceId}/command`, {
      method: "POST",
      headers: {
        "Content-Type": "application/json",
        Authorization: `Bearer ${session.token}`
      },
      body: JSON.stringify(commandBody)
    });

    if (response.status === 401 || response.status === 403) {
      clearAuthSession();
      showFeedback("Authentication required. Please log in again.", "error");
      return;
    }

    if (!response.ok) {
      throw new Error(`Command rejected (HTTP ${response.status})`);
    }

    showFeedback(`Command sent to ${deviceId}. Waiting for device reported state...`);
    setTimeout(fetchNodeData, 1500);
  } catch (err) {
    showFeedback(`Failed to send command to ${deviceId}: ${err.message}`, "error");
  }
}

// Auth & Navigation Event Listeners
document.getElementById("tab-login").addEventListener("click", () => switchAuthTab("login"));
document.getElementById("tab-register").addEventListener("click", () => switchAuthTab("register"));
document.getElementById("loginForm").addEventListener("submit", handleLogin);
document.getElementById("registerForm").addEventListener("submit", handleRegister);

document.getElementById("authBtn").addEventListener("click", () => {
  if (getAuthSession()) {
    clearAuthSession();
    showFeedback("You have been logged out.");
  } else {
    switchAuthTab("login");
  }
});

document.querySelectorAll(".nav-links a").forEach(link => {
  link.addEventListener("click", () => {
    document.querySelectorAll(".nav-links a").forEach(a => a.classList.remove("active"));
    link.classList.add("active");
  });
});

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

// Initialize auth state on page load
updateAuthUI();
