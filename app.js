
import {
    initializeApp
} from "https://www.gstatic.com/firebasejs/12.7.0/firebase-app.js";

import {
    getDatabase,
    ref,
    onValue,
    set
} from "https://www.gstatic.com/firebasejs/12.7.0/firebase-database.js";

import {
    getAuth,
    signInAnonymously
} from "https://www.gstatic.com/firebasejs/12.7.0/firebase-auth.js";


// =====================================================
// PAULENE ACTIVITY 7 - FIREBASE CONFIGURATION
// =====================================================

const firebaseConfig = {
    apiKey: "AIzaSyBNI3pcIJ-KY76QxgVEs-WRBn6yXtMZ3-4",
    authDomain: "paulene-15bb9.firebaseapp.com",
    databaseURL: "https://paulene-15bb9-default-rtdb.europe-west1.firebasedatabase.app",
    projectId: "paulene-15bb9",
    storageBucket: "paulene-15bb9.firebasestorage.app",
    messagingSenderId: "505026159895",
    appId: "1:505026159895:web:24d2b27d11416b4587c352",
    measurementId: "G-H4Q8E1KNTR"
};


// =====================================================
// INITIALIZE FIREBASE
// =====================================================

const app = initializeApp(firebaseConfig);
const database = getDatabase(app);
const auth = getAuth(app);


// =====================================================
// DATABASE REFERENCES
// =====================================================

const sensorRef = ref(database, "ESP32_Data");

const led1ControlRef = ref(database, "LED_Control/LED1");
const led2ControlRef = ref(database, "LED_Control/LED2");

const led1StatusRef = ref(database, "LED_Status/LED1");
const led2StatusRef = ref(database, "LED_Status/LED2");

const motionStatusRef = ref(database, "Motion_Status/detected");

const connectionRef = ref(database, ".info/connected");


// =====================================================
// HTML ELEMENTS
// =====================================================

const temperatureValue =
    document.getElementById("temperatureValue");

const humidityValue =
    document.getElementById("humidityValue");

const totalRecords =
    document.getElementById("totalRecords");

const graphDate =
    document.getElementById("graphDate");

const historyDate =
    document.getElementById("historyDate");

const historyTable =
    document.getElementById("historyTable");

const historyContent =
    document.getElementById("historyContent");

const toggleHistory =
    document.getElementById("toggleHistory");

const connectionDot =
    document.getElementById("connectionDot");

const connectionText =
    document.getElementById("connectionText");

const currentDateTime =
    document.getElementById("currentDateTime");

const led1Status =
    document.getElementById("led1Status");

const led2Status =
    document.getElementById("led2Status");

const led1Button =
    document.getElementById("led1Button");

const led2Button =
    document.getElementById("led2Button");

const ledMessage =
    document.getElementById("ledMessage");

const motionStatus =
    document.getElementById("motionStatus");


// =====================================================
// VARIABLES
// =====================================================

let allSensorRecords = [];
let sensorChart = null;

let led1ManualState = false;
let led2ManualState = false;

let led1ActualState = false;
let led2ActualState = false;

let currentMotionState = false;

let firebaseAuthenticated = false;


// =====================================================
// PHILIPPINE DATE AND TIME
// =====================================================

function getPhilippineDate() {
    return new Intl.DateTimeFormat("en-CA", {
        timeZone: "Asia/Manila",
        year: "numeric",
        month: "2-digit",
        day: "2-digit"
    }).format(new Date());
}


function getPhilippineTime() {
    return new Intl.DateTimeFormat("en-GB", {
        timeZone: "Asia/Manila",
        hour: "2-digit",
        minute: "2-digit",
        second: "2-digit",
        hour12: false
    }).format(new Date());
}


function updateClock() {
    if (currentDateTime) {
        const date = new Intl.DateTimeFormat("en-PH", {
            timeZone: "Asia/Manila",
            weekday: "long",
            year: "numeric",
            month: "long",
            day: "numeric"
        }).format(new Date());

        currentDateTime.textContent =
            `${date} | ${getPhilippineTime()}`;
    }
}


updateClock();
setInterval(updateClock, 1000);


// =====================================================
// DEFAULT DATE VALUES
// =====================================================

const today = getPhilippineDate();

if (graphDate) {
    graphDate.value = today;
}

if (historyDate) {
    historyDate.value = today;
}


// =====================================================
// FIREBASE AUTHENTICATION
// =====================================================

signInAnonymously(auth)
    .then(() => {

        firebaseAuthenticated = true;

        console.log(
            "[FIREBASE] Anonymous authentication successful."
        );

        // Start listeners only after authentication.

        listenToFirebaseConnection();
        listenToSensorData();
        listenToLEDStatuses();
        listenToMotionStatus();
        listenToManualControlCommands();

    })
    .catch((error) => {

        console.error("[FIREBASE AUTH ERROR]", error);

        if (connectionText) {
            connectionText.textContent = "Authentication Failed";
        }

        if (connectionDot) {
            connectionDot.classList.remove("connected");
            connectionDot.classList.add("disconnected");
        }
    });


// =====================================================
// FIREBASE CONNECTION STATUS
// =====================================================

function listenToFirebaseConnection() {

    onValue(connectionRef, (snapshot) => {

        const connected = snapshot.val() === true;

        if (connectionDot) {

            connectionDot.classList.toggle(
                "connected",
                connected
            );

            connectionDot.classList.toggle(
                "disconnected",
                !connected
            );
        }

        if (connectionText) {

            connectionText.textContent =
                connected ? "Connected" : "Disconnected";
        }
    });
}


// =====================================================
// SENSOR DATA LISTENER
// DATABASE: ESP32_Data
// =====================================================

function listenToSensorData() {

    onValue(sensorRef, (snapshot) => {

        const data = snapshot.val();

        allSensorRecords = [];

        if (!data || typeof data !== "object") {

            updateSensorDisplay(null);
            updateHistoryTable();
            updateChart();

            return;
        }

        Object.keys(data).forEach((date) => {

            const dailyRecords = data[date];

            if (
                !dailyRecords ||
                typeof dailyRecords !== "object"
            ) {
                return;
            }

            Object.keys(dailyRecords).forEach((time) => {

                const record = dailyRecords[time];

                if (
                    record &&
                    record.temperature !== undefined &&
                    record.humidity !== undefined
                ) {

                    allSensorRecords.push({

                        date,
                        time,

                        temperature: Number(
                            record.temperature
                        ),

                        humidity: Number(
                            record.humidity
                        )

                    });
                }
            });
        });


        // Sort records by date and time.

        allSensorRecords.sort((a, b) => {

            const first = `${a.date} ${a.time}`;
            const second = `${b.date} ${b.time}`;

            return first.localeCompare(second);
        });


        // Update total records.

        if (totalRecords) {

            totalRecords.textContent =
                allSensorRecords.length;
        }


        // Get latest record.

        const latestRecord =
            allSensorRecords.length > 0
                ? allSensorRecords[
                    allSensorRecords.length - 1
                ]
                : null;


        updateSensorDisplay(latestRecord);


        // Automatically show latest available date.

        if (latestRecord && graphDate) {

            graphDate.value = latestRecord.date;
        }

        if (latestRecord && historyDate) {

            if (!historyDate.value) {

                historyDate.value = latestRecord.date;
            }
        }


        updateChart();
        updateHistoryTable();

    });
}


// =====================================================
// UPDATE TEMPERATURE AND HUMIDITY DISPLAY
// =====================================================

function updateSensorDisplay(record) {

    if (!temperatureValue || !humidityValue) {
        return;
    }

    if (!record) {

        temperatureValue.textContent = "--";
        humidityValue.textContent = "--";

        return;
    }

    temperatureValue.textContent =
        `${record.temperature.toFixed(1)} °C`;

    humidityValue.textContent =
        `${record.humidity.toFixed(1)} %`;
}


// =====================================================
// CHART.JS GRAPH
// =====================================================

function updateChart() {

    const canvas =
        document.getElementById("sensorChart");

    if (!canvas || !graphDate) {
        return;
    }

    const selectedDate = graphDate.value;

    const filteredRecords =
        allSensorRecords.filter(
            record => record.date === selectedDate
        );


    const labels =
        filteredRecords.map(record => record.time);

    const temperatures =
        filteredRecords.map(
            record => record.temperature
        );

    const humidities =
        filteredRecords.map(
            record => record.humidity
        );


    if (sensorChart) {

        sensorChart.destroy();
    }


    sensorChart = new Chart(canvas, {

        type: "line",

        data: {

            labels,

            datasets: [

                {
                    label: "Temperature (°C)",

                    data: temperatures,

                    borderColor: "#d98da8",

                    backgroundColor:
                        "rgba(217, 141, 168, 0.15)",

                    borderWidth: 2,

                    tension: 0.35,

                    fill: true,

                    yAxisID: "temperatureAxis"
                },

                {
                    label: "Humidity (%)",

                    data: humidities,

                    borderColor: "#b99a5b",

                    backgroundColor:
                        "rgba(185, 154, 91, 0.12)",

                    borderWidth: 2,

                    tension: 0.35,

                    fill: true,

                    yAxisID: "humidityAxis"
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

                    display: true,

                    position: "top"
                }
            },


            scales: {

                temperatureAxis: {

                    type: "linear",

                    position: "left",

                    title: {

                        display: true,

                        text: "Temperature (°C)"
                    }
                },


                humidityAxis: {

                    type: "linear",

                    position: "right",

                    min: 0,

                    max: 100,

                    title: {

                        display: true,

                        text: "Humidity (%)"
                    },


                    grid: {

                        drawOnChartArea: false
                    }
                }
            }
        }
    });
}


// =====================================================
// HISTORY TABLE
// =====================================================

function updateHistoryTable() {

    if (!historyTable) {
        return;
    }

    const selectedDate =
        historyDate ? historyDate.value : today;


    const filteredRecords =
        allSensorRecords
            .filter(record => record.date === selectedDate)
            .sort(
                (a, b) => b.time.localeCompare(a.time)
            );


    if (historyContent) {

        historyContent.classList.remove("hidden");
    }


    if (filteredRecords.length === 0) {

        historyTable.innerHTML = `

            <tr>

                <td colspan="3" class="empty-history">

                    No records available for this date.

                </td>

            </tr>

        `;

        return;
    }


    historyTable.innerHTML =
        filteredRecords.map(record => `

            <tr>

                <td>${record.time}</td>

                <td>
                    ${record.temperature.toFixed(1)} °C
                </td>

                <td>
                    ${record.humidity.toFixed(1)} %
                </td>

            </tr>

        `).join("");
}


// =====================================================
// DATE FILTER EVENTS
// =====================================================

if (graphDate) {

    graphDate.addEventListener(
        "change",
        updateChart
    );
}


if (historyDate) {

    historyDate.addEventListener(
        "change",
        updateHistoryTable
    );
}


// =====================================================
// SHOW / HIDE HISTORY
// =====================================================

if (toggleHistory && historyContent) {

    toggleHistory.addEventListener("click", () => {

        const isHidden =
            historyContent.classList.toggle("hidden");

        toggleHistory.textContent =
            isHidden ? "Show History" : "Hide History";

    });
}


// =====================================================
// LED STATUS LISTENERS
// DATABASE: LED_Status
// =====================================================

function listenToLEDStatuses() {

    onValue(led1StatusRef, (snapshot) => {

        led1ActualState =
            snapshot.val() === true;

        updateLEDDisplay();
    });


    onValue(led2StatusRef, (snapshot) => {

        led2ActualState =
            snapshot.val() === true;

        updateLEDDisplay();
    });
}


// =====================================================
// PIR MOTION STATUS LISTENER
// DATABASE: Motion_Status/detected
// =====================================================

function listenToMotionStatus() {

    onValue(motionStatusRef, (snapshot) => {

        currentMotionState =
            snapshot.val() === true;

        updateMotionDisplay();
    });
}


// =====================================================
// MANUAL LED CONTROL COMMAND LISTENERS
// DATABASE: LED_Control
// =====================================================

function listenToManualControlCommands() {

    onValue(led1ControlRef, (snapshot) => {

        led1ManualState =
            snapshot.val() === true;

        updateLEDDisplay();
    });


    onValue(led2ControlRef, (snapshot) => {

        led2ManualState =
            snapshot.val() === true;

        updateLEDDisplay();
    });
}


// =====================================================
// UPDATE LED BUTTONS AND STATUS
// =====================================================

function updateLEDDisplay() {

    // LED 1 actual status.

    if (led1Status) {

        led1Status.textContent =
            led1ActualState ? "ON" : "OFF";

        led1Status.classList.toggle(
            "status-on",
            led1ActualState
        );

        led1Status.classList.toggle(
            "status-off",
            !led1ActualState
        );
    }


    // LED 2 actual status.

    if (led2Status) {

        led2Status.textContent =
            led2ActualState ? "ON" : "OFF";

        led2Status.classList.toggle(
            "status-on",
            led2ActualState
        );

        led2Status.classList.toggle(
            "status-off",
            !led2ActualState
        );
    }


    // LED 1 manual button.

    if (led1Button) {

        led1Button.textContent =
            led1ManualState
                ? "Turn OFF LED 1"
                : "Turn ON LED 1";

        led1Button.classList.toggle(
            "button-on",
            led1ManualState
        );
    }


    // LED 2 manual button.

    if (led2Button) {

        led2Button.textContent =
            led2ManualState
                ? "Turn OFF LED 2"
                : "Turn ON LED 2";

        led2Button.classList.toggle(
            "button-on",
            led2ManualState
        );
    }
}


// =====================================================
// UPDATE PIR DISPLAY
// =====================================================

function updateMotionDisplay() {

    if (!motionStatus) {
        return;
    }

    motionStatus.textContent =
        currentMotionState
            ? "MOTION DETECTED"
            : "NO MOTION";


    motionStatus.classList.toggle(
        "status-on",
        currentMotionState
    );


    motionStatus.classList.toggle(
        "status-off",
        !currentMotionState
    );
}


// =====================================================
// LED CONTROL MESSAGE
// =====================================================

function showLEDMessage(message) {

    if (!ledMessage) {
        return;
    }

    ledMessage.textContent = message;


    setTimeout(() => {

        if (ledMessage.textContent === message) {

            ledMessage.textContent = "";
        }

    }, 3000);
}


// =====================================================
// MANUAL LED 1 CONTROL
// =====================================================

if (led1Button) {

    led1Button.addEventListener(
        "click",
        async () => {

            if (!firebaseAuthenticated) {

                showLEDMessage(
                    "Firebase authentication is not ready."
                );

                return;
            }


            const newState = !led1ManualState;


            try {

                await set(
                    led1ControlRef,
                    newState
                );


                showLEDMessage(
                    `LED 1 manual command: ${
                        newState ? "ON" : "OFF"
                    }`
                );

            } catch (error) {

                console.error(
                    "[LED 1 CONTROL ERROR]",
                    error
                );

                showLEDMessage(
                    "Unable to control LED 1."
                );
            }
        }
    );
}


// =====================================================
// MANUAL LED 2 CONTROL
// =====================================================

if (led2Button) {

    led2Button.addEventListener(
        "click",
        async () => {

            if (!firebaseAuthenticated) {

                showLEDMessage(
                    "Firebase authentication is not ready."
                );

                return;
            }


            const newState = !led2ManualState;


            try {

                await set(
                    led2ControlRef,
                    newState
                );


                showLEDMessage(
                    `LED 2 manual command: ${
                        newState ? "ON" : "OFF"
                    }`
                );

            } catch (error) {

                console.error(
                    "[LED 2 CONTROL ERROR]",
                    error
                );

                showLEDMessage(
                    "Unable to control LED 2."
                );
            }
        }
    );
}


// =====================================================
// INITIAL DISPLAY
// =====================================================

updateLEDDisplay();

updateMotionDisplay();


console.log(
    "Paulene Activity 7 Dashboard Loaded."
);
