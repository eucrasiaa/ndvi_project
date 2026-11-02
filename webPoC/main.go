package main

//https://pkg.go.dev/github.com/tzneal/coordconv#section-readme

import (
	"fmt"
	"html/template"
	"net/http" 
	"encoding/json"
	"log"
	"strconv"
	"os"
	"os/exec"
	"sync"
	// "://github.com" 
	"github.com/golang/geo/s2"
	"github.com/tzneal/coordconv"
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
	dateStr := r.FormValue("date_range")
	date, err := strconv.Atoi(dateStr)
	var geo Geometry

	var err_conv error 
	var fullMGRS string
	if err := json.Unmarshal([]byte(geometryJson), &geo); err != nil {
		http.Error(w, "Invalid geometry JSON structure", http.StatusBadRequest)
		return
	}
	for _,item := range geo.Coordinates{
		fmt.Println(item);
	}
	for _, ring := range geo.Coordinates {
		for _, point := range ring {
			if len(point) < 2 {
				continue
			}
			lng := point[0]
			lat := point[1]
			latLng := s2.LatLngFromDegrees(lat, lng)
			fullMGRS, err_conv  = coordconv.DefaultMGRSConverter.ConvertFromGeodetic(latLng, 5)
			if err_conv != nil {
				log.Printf("Failed to convert coordinates [%f, %f]: %v", lng, lat, err_conv)
				continue
			}
			fmt.Printf("Lng/Lat: [%f, %f] -> MGRS: %s,  \tTrim: %s\n", lng, lat, fullMGRS, fullMGRS[0:5])
		}
	}
	fmt.Printf("polygon with %d coordinate points\n", len(geo.Coordinates[0]))
	fmt.Printf("Date pass: %d\n", date)

	w.WriteHeader(http.StatusOK)
	w.Write([]byte("Data successfully parsed!!! Starting execution pipeline..."))
	
	
	urls := fromYear(date, fullMGRS[0:5])


	var wg sync.WaitGroup

	for _, cmdStr := range urls {
		wg.Add(1)
		go func(c string) {
			defer wg.Done()
			log.Printf("attempting: ./vsdiurl %s", c)	
			cmd := exec.Command("./vsdiurl", c)
			cmd.Env = os.Environ() 
			out, err := cmd.CombinedOutput()
			if err != nil {
    		log.Printf("error on %s: %v | Details: %s", c, err, string(out))
				return
			}
			log.Printf("output: %s", string(out))
		}(cmdStr) 
	}

	wg.Wait() 
	log.Println("All high-performance C++ matrix processing steps finalized.")

	log/println("Spawning Unsupervised Pythong Machine Learning Clustering Pipeline.")

	mlcmd :=exec.Command("python3", "ml_classify.py", "result.tiff", "ml_classified_output.tiff")
	mlCmd.Env = os.Environ()
	mlOut, mlErr := mlCmd.CombinedOutput()
	if mlErr != nil {
		log.Pringf("CRITICAL: Python ML module classification execution failed: %v | Details: %s", mlErr, string(mlOut))
		return
	}
	log.Printf("Python Machine Learning Pipeline Successfully Finished: %s", string(mlOut))
	log.Println("All analytical systems and ML models finished. Ready for next run.")
}

