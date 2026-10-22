

let boxBox;
  const map = L.map('map').setView([39.2904, -76.6122], 13); 
  // <!-- L.tileLayer('https://{s}.tile.openstreetmap.org/{z}/{x}/{y}.png', {    attribution: '&copy; <a href="http://www.openstreetmap.org/copyright">OpenStreetMap</a>' }).addTo(map); -->
  //

  L.tileLayer('https://tile.openstreetmap.org/{z}/{x}/{y}.png', {
    maxZoom: 19,
    attribution: '&copy; <a href="https://www.openstreetmap.org/copyright">OpenStreetMap</a> contributors'
  }).addTo(map);

  // map.pm.addControls({
  //   position: 'topleft',
  //   drawCircleMarker: false,
  //   drawPolyline: false
  // });
map.pm.addControls({
  position: 'topleft',
  drawMarker: false,
  drawCircleMarker: false,
  drawPolyline: false,
  drawCircle: false,
  drawPolygon: false,
  drawText: false,
   cutMode: false,
  drawRectangle: true, 
  editMode: false,
  dragMode: false,
  removalMode: true
});
  // map.on('pm:create', (e) => {
  //   console.log('Shape drawn!', e.layer.toGeoJSON());
  // });
  //
/*
  htmx.ajax('POST', '/api/messages', {
    target: '#result-div',
    swap: 'innerHTML',
    values: {
      name: 'Alice',
      message: 'Hello from JS!'
    }
  });
  */

let currentLayer = null; 

map.on('pm:create', (e) => {
  if (currentLayer) {
    map.removeLayer(currentLayer);
  }
  currentLayer = e.layer;

  const geoJsonData = e.layer.toGeoJSON();
  boxBox = geoJsonData.geometry;
  console.log('Shape drawn!', geoJsonData);
  document.getElementById('geoJsonInput').value = JSON.stringify(geoJsonData.geometry);
});

map.on('pm:remove', (e) => {
  if (currentLayer === e.layer) {
    currentLayer = null;
    document.getElementById('geoJsonInput').value = '';
  }
});
const allowedMinDate = "2010-01-01"; 
const allowedMaxDate = "2026-05-01";

flatpickr("#dateRange", {
  // mode: "range",
  dateFormat: "Y",
  minDate: allowedMinDate,
  maxDate: allowedMaxDate,
  onChange: function(selectedDates, dateStr, instance) {
    if (selectedDates.length === 2) {
      const startTime = selectedDates[0].getTime();
      const endTime = selectedDates[1].getTime();
      const diffDays = Math.ceil((endTime - startTime) / (1000 * 60 * 60 * 24));
      if (diffDays > 365) {
        alert("The maximum allowed date range is 365 days. Please select a shorter range.");
        instance.clear(); 
      }
    }
  }
});
// flatpickr("#dateRange", {
//   mode: "range",
//   dateFormat: "Y-m-d",
//   minDate: allowedMinDate,
//   maxDate: allowedMaxDate,
//   onChange: function(selectedDates, dateStr, instance) {
//     if (selectedDates.length === 2) {
//       const startTime = selectedDates[0].getTime();
//       const endTime = selectedDates[1].getTime();
//       const diffDays = Math.ceil((endTime - startTime) / (1000 * 60 * 60 * 24));
//
//       if (diffDays > 365) {
//         alert("The maximum allowed date range is 365 days. :(");
//         instance.clear();
//       }
//     }
//   }
// });
