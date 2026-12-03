
import { initializeApp } from "https://www.gstatic.com/firebasejs/12.7.0/firebase-app.js";

import {
  getDatabase,
  ref,
  onValue,
  set
} from "https://www.gstatic.com/firebasejs/12.7.0/firebase-database.js";

import {
  getAuth,
  signInAnonymously,
  onAuthStateChanged
} from "https://www.gstatic.com/firebasejs/12.7.0/firebase-auth.js";

// ============================================================
// JANICA FIREBASE CONFIGURATION
// ============================================================

const firebaseConfig = {
  apiKey: "AIzaSyAazHXV6k9HxJBV8GfHVCIDnDkaIVTytKE",
  authDomain: "jancal-fdf43.firebaseapp.com",
  databaseURL: "https://jancal-fdf43-default-rtdb.firebaseio.com",
  projectId: "jancal-fdf43",
  storageBucket: "jancal-fdf43.firebasestorage.app",
  messagingSenderId: "185115630186",
  appId: "1:185115630186:web:6382f7c91f42d179800813",
  measurementId: "G-JC48WSNV1G"
};

const app = initializeApp(firebaseConfig);
const database = getDatabase(app);
const auth = getAuth(app);

// ============================================================
// DOM ELEMENTS
// ============================================================

const firebaseStatus = document.getElementById("firebaseStatus");

const currentTemperature =
  document.getElementById("currentTemperature");

const currentHumidity =
  document.getElementById("currentHumidity");

const graphDate = document.getElementById("graphDate");
const historyDate = document.getElementById("historyDate");

const historyContent =
  document.getElementById("historyContent");

const toggleHistory =
  document.getElementById("toggleHistory");

const historyTableBody =
  document.getElementById("historyTableBody");

const recordCount =
  document.getElementById("recordCount");

const relay1Button =
  document.getElementById("relay1Button");

const relay2Button =
  document.getElementById("relay2Button");

const relay1Status =
  document.getElementById("relay1Status");

const relay2Status =
  document.getElementById("relay2Status");

const relayMessage =
  document.getElementById("relayMessage");

// ============================================================
// VARIABLES
// ============================================================

let allSensorData = {};
let selectedDate = "";
let sensorChart = null;

let relay1CurrentState = false;
let relay2CurrentState = false;

let dashboardAuthenticated = false;

// ============================================================
// STATUS
// ============================================================

function setFirebaseStatus(message, type) {
  firebaseStatus.textContent = message;
  firebaseStatus.className = "status " + type;
}

function setRelayMessage(message) {
  relayMessage.textContent = message;
}

// ============================================================
// FORMATTERS
// ============================================================

function toNumber(value) {
  const number = Number(value);
  return Number.isFinite(number) ? number : null;
}

function formatNumber(value) {
  const number = toNumber(value);
  return number === null ? "--" : number.toFixed(1);
}

function getSortedDates() {
  return Object.keys(allSensorData || {})
    .filter(date => allSensorData[date] &&
      typeof allSensorData[date] === "object")
    .sort((a, b) => b.localeCompare(a));
}

// ============================================================
// LATEST SENSOR READING
// ============================================================

function getLatestReading() {
  const dates = getSortedDates();

  for (const date of dates) {
    const readings = allSensorData[date];

    const times = Object.keys(readings || {})
      .sort((a, b) => b.localeCompare(a));

    for (const time of times) {
      const reading = readings[time];

      if (
        reading &&
        reading.temperature !== undefined &&
        reading.humidity !== undefined
      ) {
        return reading;
      }
    }
  }

  return null;
}

function updateCurrentReading() {
  const latest = getLatestReading();

  if (!latest) {
    currentTemperature.textContent = "-- °C";
    currentHumidity.textContent = "-- %";
    return;
  }

  currentTemperature.textContent =
    formatNumber(latest.temperature) + " °C";

  currentHumidity.textContent =
    formatNumber(latest.humidity) + " %";
}

// ============================================================
// DATE SELECTORS
// ============================================================

function populateDateSelect(selectElement) {
  const dates = getSortedDates();

  const previousValue = selectElement.value;

  selectElement.innerHTML = "";

  if (dates.length === 0) {
    const option = document.createElement("option");
    option.value = "";
    option.textContent = "No data available";
    selectElement.appendChild(option);
    return;
  }

  dates.forEach(date => {
    const option = document.createElement("option");
    option.value = date;
    option.textContent = date;
    selectElement.appendChild(option);
  });

  if (dates.includes(previousValue)) {
    selectElement.value = previousValue;
  } else if (dates.includes(selectedDate)) {
    selectElement.value = selectedDate;
  } else {
    selectElement.value = dates[0];
  }
}

function populateAllDateSelectors() {
  populateDateSelect(graphDate);
  populateDateSelect(historyDate);

  if (!selectedDate) {
    selectedDate = getSortedDates()[0] || "";
  }

  if (selectedDate) {
    graphDate.value = selectedDate;
    historyDate.value = selectedDate;
  }
}

// ============================================================
// READINGS FOR SELECTED DATE
// ============================================================

function getReadingsForDate(date) {
  if (!date || !allSensorData[date]) {
    return [];
  }

  const readings = allSensorData[date];

  return Object.keys(readings)
    .sort((a, b) => a.localeCompare(b))
    .map(time => ({
      time,
      temperature: toNumber(readings[time]?.temperature),
      humidity: toNumber(readings[time]?.humidity)
    }))
    .filter(item =>
      item.temperature !== null &&
      item.humidity !== null
    );
}

// ============================================================
// GRAPH
// ============================================================

function updateChart() {
  const date = graphDate.value || selectedDate;
  const readings = getReadingsForDate(date);

  const labels = readings.map(item => item.time);

  const temperatureData = readings.map(
    item => item.temperature
  );

  const humidityData = readings.map(
    item => item.humidity
  );

  const ctx = document
    .getElementById("sensorChart")
    .getContext("2d");

  if (sensorChart) {
    sensorChart.destroy();
  }

  sensorChart = new Chart(ctx, {
    type: "line",

    data: {
      labels,

      datasets: [
        {
          label: "Temperature (°C)",
          data: temperatureData,
          borderColor: "#344773",
          backgroundColor: "rgba(52, 71, 115, 0.12)",
          borderWidth: 2,
          pointRadius: 2,
          pointHoverRadius: 5,
          tension: 0.25,
          fill: false,
          yAxisID: "y"
        },
        {
          label: "Humidity (%)",
          data: humidityData,
          borderColor: "#9b83b8",
          backgroundColor: "rgba(155, 131, 184, 0.12)",
          borderWidth: 2,
          pointRadius: 2,
          pointHoverRadius: 5,
          tension: 0.25,
          fill: false,
          yAxisID: "y1"
        }
      ]
    },

    options: {
      responsive: true,
      maintainAspectRatio: false,
      interaction: {
        mode: "index",
        intersect: false
      },

      plugins: {
        legend: {
          position: "top"
        }
      },

      scales: {
        x: {
          title: {
            display: true,
            text: "Time"
          }
        },

        y: {
          type: "linear",
          position: "left",
          title: {
            display: true,
            text: "Temperature (°C)"
          },
          beginAtZero: false
        },

        y1: {
          type: "linear",
          position: "right",
          title: {
            display: true,
            text: "Humidity (%)"
          },
          min: 0,
          max: 100,
          grid: {
            drawOnChartArea: false
          }
        }
      }
    }
  });
}

// ============================================================
// HISTORY TABLE
// ============================================================

function updateHistory() {
  const date = historyDate.value || selectedDate;
  const readings = getReadingsForDate(date);

  historyTableBody.innerHTML = "";

  recordCount.textContent =
    readings.length + (readings.length === 1 ? " record" : " records");

  if (readings.length === 0) {
    const row = document.createElement("tr");
    const cell = document.createElement("td");

    cell.colSpan = 3;
    cell.className = "empty-row";
    cell.textContent = "No records available";

    row.appendChild(cell);
    historyTableBody.appendChild(row);
    return;
  }

  readings.slice().reverse().forEach(item => {
    const row = document.createElement("tr");

    const timeCell = document.createElement("td");
    const temperatureCell = document.createElement("td");
    const humidityCell = document.createElement("td");

    timeCell.textContent = item.time;
    temperatureCell.textContent =
      item.temperature.toFixed(1) + " °C";

    humidityCell.textContent =
      item.humidity.toFixed(1) + " %";

    row.appendChild(timeCell);
    row.appendChild(temperatureCell);
    row.appendChild(humidityCell);

    historyTableBody.appendChild(row);
  });
}

// ============================================================
// DASHBOARD UPDATE
// ============================================================

function updateDashboard() {
  populateAllDateSelectors();
  updateCurrentReading();
  updateChart();
  updateHistory();
}

// ============================================================
// RELAY DISPLAY
// ============================================================

function updateRelayDisplay(
  state,
  statusElement,
  buttonElement,
  relayName
) {
  statusElement.textContent = state ? "ON" : "OFF";
  statusElement.className =
    "relay-state " + (state ? "on" : "off");

  buttonElement.textContent =
    state ? "Turn OFF" : "Turn ON";

  buttonElement.disabled = !dashboardAuthenticated;
}

function updateBothRelayDisplays() {
  updateRelayDisplay(
    relay1CurrentState,
    relay1Status,
    relay1Button,
    "LED1"
  );

  updateRelayDisplay(
    relay2CurrentState,
    relay2Status,
    relay2Button,
    "LED2"
  );
}

// ============================================================
// RELAY COMMANDS
// ============================================================

async function sendRelayCommand(relayName, newState) {
  if (!dashboardAuthenticated) {
    setRelayMessage("Dashboard is not authenticated.");
    return;
  }

  const button =
    relayName === "LED1" ? relay1Button : relay2Button;

  button.disabled = true;
  setRelayMessage("Sending " + relayName + " command...");

  try {
    await set(
      ref(database, "Relay_Control/" + relayName),
      newState
    );

    setRelayMessage(
      relayName + " command sent: " +
      (newState ? "ON" : "OFF")
    );
  } catch (error) {
    console.error("[RELAY COMMAND ERROR]", error);
    setRelayMessage("Relay command failed: " + error.message);
  } finally {
    updateBothRelayDisplays();
  }
}

relay1Button.addEventListener("click", () => {
  sendRelayCommand("LED1", !relay1CurrentState);
});

relay2Button.addEventListener("click", () => {
  sendRelayCommand("LED2", !relay2CurrentState);
});

// ============================================================
// FIREBASE SENSOR LISTENER
// ============================================================

function startSensorListener() {
  const dataRef = ref(database, "ESP32_Data");

  onValue(
    dataRef,

    snapshot => {
      allSensorData = snapshot.val() || {};

      setFirebaseStatus("Firebase Connected", "connected");

      updateDashboard();
    },

    error => {
      console.error("[SENSOR FIREBASE ERROR]", error);

      setFirebaseStatus(
        "Firebase Error: " + error.message,
        "disconnected"
      );
    }
  );
}

// ============================================================
// FIREBASE RELAY STATUS LISTENERS
// ============================================================

function startRelayListeners() {
  onValue(
    ref(database, "Relay_Status/LED1"),

    snapshot => {
      relay1CurrentState = snapshot.val() === true;
      updateBothRelayDisplays();
    },

    error => {
      console.error("[RELAY 1 STATUS ERROR]", error);
      setRelayMessage("Cannot read Relay 1 status.");
    }
  );

  onValue(
    ref(database, "Relay_Status/LED2"),

    snapshot => {
      relay2CurrentState = snapshot.val() === true;
      updateBothRelayDisplays();
    },

    error => {
      console.error("[RELAY 2 STATUS ERROR]", error);
      setRelayMessage("Cannot read Relay 2 status.");
    }
  );
}

// ============================================================
// AUTHENTICATION
// ============================================================

setFirebaseStatus("Signing in to Firebase...", "connecting");

signInAnonymously(auth).catch(error => {
  console.error("[FIREBASE AUTH ERROR]", error);

  setFirebaseStatus(
    "Authentication Error: " + error.message,
    "disconnected"
  );
});

onAuthStateChanged(auth, user => {
  if (user) {
    if (dashboardAuthenticated) {
      return;
    }

    dashboardAuthenticated = true;

    setFirebaseStatus("Firebase Connected", "connected");
    setRelayMessage("Dashboard authenticated.");

    updateBothRelayDisplays();

    startSensorListener();
    startRelayListeners();
  } else {
    dashboardAuthenticated = false;

    relay1Button.disabled = true;
    relay2Button.disabled = true;

    setFirebaseStatus(
      "Not authenticated",
      "disconnected"
    );
  }
});

// ============================================================
// DATE SELECTORS
// ============================================================

graphDate.addEventListener("change", () => {
  selectedDate = graphDate.value;
  historyDate.value = selectedDate;

  updateChart();
  updateHistory();
});

historyDate.addEventListener("change", () => {
  selectedDate = historyDate.value;
  graphDate.value = selectedDate;

  updateChart();
  updateHistory();
});

// ============================================================
// SHOW / HIDE HISTORY
// ============================================================

toggleHistory.addEventListener("click", () => {
  historyContent.classList.toggle("hidden");

  toggleHistory.textContent =
    historyContent.classList.contains("hidden")
      ? "Show History"
      : "Hide History";
});

console.log("[JANICA] Firebase dashboard initialized.");
