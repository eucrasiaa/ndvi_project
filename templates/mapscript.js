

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

  //const geoJsonData = e.layer.toGeoJSON();

  // fixed size optimizations for parsing later!
  const geoJsonData = e.layer.toGeoJSON(6);
  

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
// it started  November 28, 2015 
const allowedMinDate = "2016-01-01"; 
const allowedMaxDate = "2026-05-01";


const theelemyearbox = document.getElementById("year_in");
const endYear = new Date(allowedMinDate).getFullYear()+1; 
const beginYear = new Date().getFullYear();

for (let _y = beginYear; _y >= endYear; _y--) {
  const option = document.createElement("option");
  option.value= _y;
  option.text= _y;
  theelemyearbox.appendChild(option);
}

// flatpickr("#dateRange_yr", {
//   // mode: "range",
//   dateFormat: "Y",
//   minDate: allowedMinDate,
//   maxDate: allowedMaxDate,
//   onChange: function(selectedDates, dateStr, instance) {
//     if (selectedDates.length === 2) {
//       const startTime = selectedDates[0].getTime();
//       const endTime = selectedDates[1].getTime();
//       const diffDays = Math.ceil((endTime - startTime) / (1000 * 60 * 60 * 24));
//       if (diffDays > 365) {
//         alert("The maximum allowed date range is 365 days. Please select a shorter range.");
//         instance.clear(); 
//       }
//     }
//   }
// });
flatpickr("#dateRange", {
  mode: "range",
  dateFormat: "Y-m-d",
  minDate: allowedMinDate,
  maxDate: allowedMaxDate,
  onChange: function(selectedDates, dateStr, instance) {
    if (selectedDates.length === 2) {
      const startTime = selectedDates[0].getTime();
      const endTime = selectedDates[1].getTime();
      const diffDays = Math.ceil((endTime - startTime) / (1000 * 60 * 60 * 24));

      if (diffDays > 365) {
        alert("The maximum allowed date range is 365 days. :(");
        instance.clear();
      }
    }
  }
});
//
//


var boxGeoJSON = {
  "type": "Feature",
  "geometry": {
    "type": "Polygon",
    "coordinates": [[
     [-76.666177, 39.270404], [-76.666177, 39.298041], [-76.611228, 39.298041], [-76.611228, 39.270404], [-76.666177, 39.270404]
    ]]
  }
};
function forceFetch(){
fetch("http://localhost:8080/api/submit-gis", {
  "headers": {
    "accept": "*/*",
    "accept-language": "en-US,en;q=0.9",
    "content-type": "application/x-www-form-urlencoded",
    "hx-current-url": "http://localhost:8080/",
    "hx-request": "true",
    "hx-target": "result",
    "hx-trigger": "gisForm",
    "Referer": "http://localhost:8080/"
  },
  "body": "date_range=2026&geometry=%7B%22type%22%3A%22Polygon%22%2C%22coordinates%22%3A%5B%5B%5B-76.666177%2C39.270404%5D%2C%5B-76.666177%2C39.298041%5D%2C%5B-76.611228%2C39.298041%5D%2C%5B-76.611228%2C39.270404%5D%2C%5B-76.666177%2C39.270404%5D%5D%5D%7D",
  "method": "POST"
});
}


function setupDemo(){
 document.getElementById("dateRange").value = "2026";
 document.getElementById("year_in").value = "2026";

  L.geoJSON(boxGeoJSON, {
    style: {
      color: '#66aaFF',
      weight: 2,
      fillOpacity: 0.2
    }
  }).addTo(map);


  document.getElementById('geoJsonInput').value = JSON.stringify(boxGeoJSON.geometry);
}

const checkBoxSubmit = document.getElementById("submitButton");
checkBoxSubmit.addEventListener('change', function() {
  console.log(checkBoxSubmit.checked)
})
