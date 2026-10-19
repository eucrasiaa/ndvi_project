package main

import (
	"fmt"
	"html/template"
	"net/http" 
	"encoding/json"
	"strings"
	"time"
)
type Geometry struct {
	Type        string        `json:"type"`
	Coordinates [][][]float64 `json:"coordinates"`
}
// func main() {
//     fmt.Println("hiya, will!")
// }
var templates = template.Must(template.ParseFiles("templates/index.html"))

func main() {

	fs := http.FileServer(http.Dir("templates"))
	http.Handle("/templates/", http.StripPrefix("/templates/", fs))

	http.HandleFunc("/", handleHome)
	http.HandleFunc("/api/submit-gis", handleSendMessage)
	fmt.Println("Server starting on http://localhost:8080...")
	if err := http.ListenAndServe(":8080", nil); err != nil {
		panic(err)
	}
}

func handleHome(w http.ResponseWriter, r *http.Request) {
	if r.URL.Path != "/" {
		http.NotFound(w, r)
		return
	}
	templates.ExecuteTemplate(w, "index.html", nil)
}

func handleSendMessage(w http.ResponseWriter, r *http.Request) {
	if r.Method != http.MethodPost {
		http.Error(w, "Method not allowed", http.StatusMethodNotAllowed)
		return
	}
	err := r.ParseForm()
	if err != nil {
		http.Error(w, "Bad Request", http.StatusBadRequest)
		return
	}
	geometryJson := r.FormValue("geometry")
	dateRangeStr := r.FormValue("date_range")

	var geo Geometry
	if err := json.Unmarshal([]byte(geometryJson), &geo); err != nil {
		http.Error(w, "Invalid geometry JSON structure", http.StatusBadRequest)
		return
	}

	dates := strings.Split(dateRangeStr, " to ")
	if len(dates) != 2 {
		http.Error(w, "Invalid date range format. Expected 'YYYY-MM-DD to YYYY-MM-DD'", http.StatusBadRequest)
		return
	}

	const layout = "2006-01-02"
	startDate, errStart := time.Parse(layout, strings.TrimSpace(dates[0]))
	endDate, errEnd := time.Parse(layout, strings.TrimSpace(dates[1]))

	if errStart != nil || errEnd != nil {
		http.Error(w, "Error parsing date strings into timestamps", http.StatusBadRequest)
		return
	}

	fmt.Printf("polygon with %d coordinate points\n", len(geo.Coordinates[0]))
	fmt.Printf("Date pass: %s -> %s\n", startDate.Format(layout), endDate.Format(layout))

	w.WriteHeader(http.StatusOK)
	w.Write([]byte("Data successfully parsed"))
}
