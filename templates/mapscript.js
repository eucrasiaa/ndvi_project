const map = L.map("map").setView([39.2904, -76.6122], 12);
L.tileLayer("https://tile.openstreetmap.org/{z}/{x}/{y}.png", {
  maxZoom: 19,
  attribution: '&copy; <a href="https://www.openstreetmap.org/copyright">OpenStreetMap</a> contributors'
}).addTo(map);

map.pm.addControls({
  position: "topleft",
  drawMarker: false,
  drawCircleMarker: false,
  drawPolyline: false,
  drawCircle: false,
  drawPolygon: false,
  drawText: false,
  drawRectangle: true,
  editMode: false,
  dragMode: false,
  removalMode: true
});

const form = document.getElementById("gisForm");
const geometryInput = document.getElementById("geoJsonInput");
const dateInput = document.getElementById("dateRange");
const submitButton = document.getElementById("submitButton");
const resultRegion = document.getElementById("result");
const noValidPixelsError = "AOI contains no valid NDVI pixels after masking";
let currentLayer = null;

map.on("pm:create", (event) => {
  if (currentLayer) map.removeLayer(currentLayer);
  currentLayer = event.layer;
  geometryInput.value = JSON.stringify(currentLayer.toGeoJSON(6).geometry);
});

map.on("pm:remove", (event) => {
  if (currentLayer === event.layer) {
    currentLayer = null;
    geometryInput.value = "";
  }
});

flatpickr(dateInput, {
  mode: "range",
  dateFormat: "Y-m-d",
  conjunction: " to ",
  minDate: "2016-01-01",
  maxDate: "today"
});

document.getElementById("demoButton").addEventListener("click", () => {
  if (currentLayer) map.removeLayer(currentLayer);
  const example = {
    type: "Feature",
    geometry: {
      type: "Polygon",
      coordinates: [[
        [-76.666177, 39.270404],
        [-76.666177, 39.298041],
        [-76.611228, 39.298041],
        [-76.611228, 39.270404],
        [-76.666177, 39.270404]
      ]]
    }
  };
  currentLayer = L.geoJSON(example, {
    style: { color: "#2374ab", weight: 2, fillOpacity: 0.15 }
  }).addTo(map);
  map.fitBounds(currentLayer.getBounds());
  geometryInput.value = JSON.stringify(example.geometry);
  dateInput._flatpickr.setDate(["2025-01-01", "2025-06-30"], true);
});

form.addEventListener("submit", async (event) => {
  event.preventDefault();
  if (!geometryInput.value) {
    showMessage("Choose the rectangle tool and click two opposite corners on the map.", true);
    return;
  }

  submitButton.disabled = true;
  submitButton.textContent = "Searching and processing...";
  resultRegion.setAttribute("aria-busy", "true");
  showMessage("Searching the catalog and processing selected scenes...");
  try {
    const response = await fetch("/api/submit-gis", {
      method: "POST",
      body: new FormData(form)
    });
    const payload = await response.json();
    if (!response.ok) {
      throw new Error(payload.error || `Request failed (${response.status})`);
    }
    renderAnalysis(payload);
  } catch (error) {
    showMessage(error.message || "Analysis request failed.", true);
  } finally {
    submitButton.disabled = false;
    submitButton.textContent = "Analyze rectangle";
    resultRegion.setAttribute("aria-busy", "false");
  }
});

function showMessage(message, isError = false) {
  resultRegion.replaceChildren();
  const notice = document.createElement("p");
  notice.className = isError ? "notice error" : "notice";
  notice.textContent = message;
  resultRegion.appendChild(notice);
}

function renderAnalysis(data) {
  resultRegion.replaceChildren();
  const noClearPixels = data.scenes.filter((scene) => scene.error === noValidPixelsError).length;
  const otherFailures = data.scenes.length - data.succeeded - noClearPixels;

  const summary = document.createElement("section");
  summary.className = "result-summary";
  const summaryTitle = document.createElement("h2");
  summaryTitle.className = "summary-title";
  summaryTitle.textContent = "Analysis summary";
  summary.appendChild(summaryTitle);

  const summaryCopy = document.createElement("p");
  summaryCopy.className = "summary-copy";
  summaryCopy.textContent =
    `${data.succeeded} of ${data.selected} monthly scenes produced usable NDVI ` +
    `from ${data.start_date} to ${data.end_date}.`;
  summary.appendChild(summaryCopy);

  const metrics = document.createElement("div");
  metrics.className = "summary-metrics";
  metrics.append(
    makeMetric(data.selected, "Scenes selected"),
    makeMetric(data.succeeded, "NDVI results"),
    makeMetric(noClearPixels, "No clear pixels")
  );
  summary.appendChild(metrics);

  if (noClearPixels > 0) {
    const note = document.createElement("p");
    note.className = "masking-note";
    note.textContent =
      `${noClearPixels} scene(s) had no unmasked pixels inside the rectangle. ` +
      "Cloud and quality masking can cause this; it does not mean the dates are invalid.";
    summary.appendChild(note);
  }
  if (otherFailures > 0) {
    const note = document.createElement("p");
    note.className = "notice error";
    note.textContent = `${otherFailures} scene(s) could not be processed. See the scene results for details.`;
    summary.appendChild(note);
  }
  resultRegion.appendChild(summary);

  const successful = data.scenes.filter((scene) => scene.status === "ok");
  const chartPanel = document.createElement("section");
  chartPanel.className = "chart-panel";
  const chartHeading = document.createElement("h2");
  chartHeading.className = "panel-heading";
  chartHeading.textContent = "NDVI timeline";
  chartPanel.appendChild(chartHeading);
  if (successful.length) {
    chartPanel.appendChild(makeTimeline(successful));
  } else {
    const empty = document.createElement("p");
    empty.className = "notice error";
    empty.textContent = "No usable NDVI values were available to plot for this rectangle and date range.";
    chartPanel.appendChild(empty);
  }
  resultRegion.appendChild(chartPanel);

  const scenePanel = document.createElement("section");
  scenePanel.className = "scene-panel";
  const sceneHeading = document.createElement("h2");
  sceneHeading.className = "panel-heading";
  sceneHeading.textContent = "Scene results";
  scenePanel.appendChild(sceneHeading);
  scenePanel.appendChild(makeSceneTable(data.scenes));
  resultRegion.appendChild(scenePanel);
}

function makeMetric(value, label) {
  const metric = document.createElement("div");
  metric.className = "metric";
  const metricValue = document.createElement("span");
  metricValue.className = "metric-value";
  metricValue.textContent = value;
  const metricLabel = document.createElement("span");
  metricLabel.className = "metric-label";
  metricLabel.textContent = label;
  metric.append(metricValue, metricLabel);
  return metric;
}

function makeTimeline(scenes) {
  const namespace = "http://www.w3.org/2000/svg";
  const svg = document.createElementNS(namespace, "svg");
  const width = 960;
  const height = 430;
  const margin = { top: 28, right: 24, bottom: 58, left: 62 };
  const plotWidth = width - margin.left - margin.right;
  const plotHeight = height - margin.top - margin.bottom;
  const timestamps = scenes.map((scene) => Date.parse(`${scene.date}T00:00:00Z`));
  const minDate = Math.min(...timestamps);
  const maxDate = Math.max(...timestamps);
  const x = (time) => margin.left + (maxDate === minDate
    ? plotWidth / 2
    : ((time - minDate) / (maxDate - minDate)) * plotWidth);
  const y = (value) => margin.top + ((1 - value) / 2) * plotHeight;

  svg.setAttribute("viewBox", `0 0 ${width} ${height}`);
  svg.setAttribute("role", "img");
  svg.setAttribute("aria-label", "NDVI timeline by acquisition date");
  appendSvgText(svg, width / 2, 18, "Mean NDVI by date and tile", "chart-title");

  for (const tick of [-1, -0.5, 0, 0.5, 1]) {
    const tickY = y(tick);
    appendSvgLine(svg, margin.left, tickY, width - margin.right, tickY, "grid");
    appendSvgText(svg, margin.left - 10, tickY + 4, tick.toFixed(1), "axis-label", "end");
  }
  appendSvgLine(svg, margin.left, margin.top, margin.left, height - margin.bottom, "axis");
  appendSvgLine(svg, margin.left, height - margin.bottom,
    width - margin.right, height - margin.bottom, "axis");
  const dateTicks = Math.min(5, Math.max(2, scenes.length));
  for (let index = 0; index < dateTicks; index++) {
    const time = minDate + ((maxDate - minDate) * index) / (dateTicks - 1);
    const tickX = x(time);
    appendSvgLine(svg, tickX, height - margin.bottom, tickX,
      height - margin.bottom + 5, "axis");
    appendSvgText(svg, tickX, height - margin.bottom + 22,
      new Date(time).toISOString().slice(0, 10), "axis-label");
  }
  appendSvgText(svg, 18, margin.top + plotHeight / 2, "NDVI", "axis-title");
  appendSvgText(svg, margin.left + plotWidth / 2, height - 12, "Acquisition date", "axis-title");

  const tileGroups = new Map();
  for (const scene of scenes) {
    if (!tileGroups.has(scene.tile)) tileGroups.set(scene.tile, []);
    tileGroups.get(scene.tile).push(scene);
  }
  const colors = ["#1769aa", "#d1495b", "#2a9d8f", "#8a5fbf", "#e08e0b"];
  let colorIndex = 0;
  for (const [tile, points] of tileGroups) {
    points.sort((a, b) => a.date.localeCompare(b.date));
    const color = colors[colorIndex++ % colors.length];
    const path = points.map((scene, index) => {
      const time = Date.parse(`${scene.date}T00:00:00Z`);
      return `${index ? "L" : "M"}${x(time)},${y(scene.mean_ndvi)}`;
    }).join(" ");
    const series = document.createElementNS(namespace, "path");
    series.setAttribute("d", path);
    series.setAttribute("class", "series");
    series.setAttribute("stroke", color);
    svg.appendChild(series);

    for (const scene of points) {
      const pointX = x(Date.parse(`${scene.date}T00:00:00Z`));
      appendSvgLine(svg, pointX, y(scene.min_ndvi), pointX, y(scene.max_ndvi), "range", color);
      const marker = document.createElementNS(namespace, "circle");
      marker.setAttribute("cx", pointX);
      marker.setAttribute("cy", y(scene.mean_ndvi));
      marker.setAttribute("r", "4");
      marker.setAttribute("fill", color);
      const tooltip = document.createElementNS(namespace, "title");
      tooltip.textContent = `${scene.date} ${tile}: mean ${scene.mean_ndvi.toFixed(3)}`;
      marker.appendChild(tooltip);
      svg.appendChild(marker);
    }
    appendSvgText(svg, width - margin.right - 8, margin.top + 16 * colorIndex,
      tile, "legend", "end", color);
  }

  return svg;
}

function appendSvgLine(svg, x1, y1, x2, y2, className, stroke) {
  const line = document.createElementNS("http://www.w3.org/2000/svg", "line");
  line.setAttribute("x1", x1);
  line.setAttribute("y1", y1);
  line.setAttribute("x2", x2);
  line.setAttribute("y2", y2);
  line.setAttribute("class", className);
  if (stroke) line.setAttribute("stroke", stroke);
  svg.appendChild(line);
}

function appendSvgText(svg, x, y, value, className, anchor = "middle", fill) {
  const text = document.createElementNS("http://www.w3.org/2000/svg", "text");
  text.setAttribute("x", x);
  text.setAttribute("y", y);
  text.setAttribute("text-anchor", anchor);
  text.setAttribute("class", className);
  if (fill) text.setAttribute("fill", fill);
  text.textContent = value;
  svg.appendChild(text);
}

function makeSceneTable(scenes) {
  const wrapper = document.createElement("div");
  wrapper.className = "table-scroll";
  const table = document.createElement("table");
  table.className = "scene-table";
  const headers = ["Date", "Tile", "Cloud cover", "Mean NDVI", "Range", "Status"];
  const head = table.createTHead().insertRow();
  for (const value of headers) {
    const cell = document.createElement("th");
    cell.scope = "col";
    cell.textContent = value;
    head.appendChild(cell);
  }
  const body = table.createTBody();
  for (const scene of scenes) {
    const row = body.insertRow();
    const values = [
      scene.date,
      scene.tile,
      `${scene.cloud_cover.toFixed(1)}%`,
      scene.mean_ndvi == null ? "--" : scene.mean_ndvi.toFixed(3),
      scene.min_ndvi == null || scene.max_ndvi == null
        ? "--"
        : `${scene.min_ndvi.toFixed(3)} to ${scene.max_ndvi.toFixed(3)}`,
    ];
    for (const value of values) {
      const cell = row.insertCell();
      cell.textContent = value;
    }
    const statusCell = row.insertCell();
    const status = document.createElement("span");
    status.className = "status";
    if (scene.status === "ok") {
      status.classList.add("status-success");
      status.textContent = "Processed";
    } else if (scene.error === noValidPixelsError) {
      status.classList.add("status-empty");
      status.textContent = "No clear pixels";
      status.title = "Cloud and quality masking left no valid pixels inside the rectangle.";
    } else {
      status.classList.add("status-error");
      status.textContent = "Processing failed";
      status.title = scene.error || "No failure details were provided.";
    }
    statusCell.appendChild(status);
  }
  wrapper.appendChild(table);
  return wrapper;
}
