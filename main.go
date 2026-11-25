package main

//https://pkg.go.dev/github.com/tzneal/coordconv#section-readme

import (
	"context"
	"encoding/json"
	"fmt"
	"html/template"
	"log"
	"net/http"
	"os"
	"os/exec"
	"strconv"
	// "sync"

	// "://github.com"
	"github.com/golang/geo/s2"
	"github.com/tzneal/coordconv"
)

var downloadSem = make(chan struct{}, 2)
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
		http.Error(w, "bad request", http.StatusBadRequest)
		return
	}
  // for debug  sake. tighter dates later is prolly better?
	justYearStr := r.FormValue("year_only")
	justYear, err := strconv.Atoi(justYearStr)
	//  end
	geometryJson := r.FormValue("geometry")
	dateStr := r.FormValue("date_range")

	date, err := strconv.Atoi(dateStr)
	fmt.Print("\n\n\n ===-=== recieved request: \n \n" )

	var geo Geometry

	var err_conv error 
	var fullMGRS string
	if err := json.Unmarshal([]byte(geometryJson), &geo); err != nil {
		http.Error(w, "miscontrusted geometry JSON structure", http.StatusBadRequest)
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
	fmt.Printf("debug jsut as year pass: %d\n", justYear )
	fmt.Printf("FANCY Date pass: %d\n", date)

	w.WriteHeader(http.StatusOK)
	w.Write([]byte("Data successfully parsed!!!  "))
	


	urls := fromYear(justYear, fullMGRS[0:5])
	// urls := fromYear(date, fullMGRS[0:5])

	if err := fetchGranules(r.Context(), urls); err != nil {
		log.Printf("Download failed: %v", err)
		http.Error(w, "Failed to fetch granules", http.StatusInternalServerError)
		return
	}
	log.Println("All commands finished. Ready for next run.")
	// var wg sync.WaitGroup
	//
	// for _, cmdStr := range urls {
	// 	wg.Add(1)
	// 	go func(c string) {
	// 		defer wg.Done()
	// 		log.Printf("attempting: ./bins/vsdiurl %s", c)	
	// 		cmd := exec.Command("./bins/vsicurl", c)
	// 		cmd.Env = os.Environ() 
	// 		out, err := cmd.CombinedOutput()
	// 		if err != nil {
	//    		log.Printf("error on %s: %v | Details: %s", c, err, string(out))
	// 			return
	// 		}
	// 		log.Printf("output: %s", string(out))
	// 	}(cmdStr) 
	// }
	//
	// wg.Wait() 
	log.Println("All commands finished. Ready for next run.")
}

func fetchGranules(ctx context.Context, urls []string) error {
	if len(urls) == 0 {
		return nil
	}

	// Acquire semaphore slot (respecting HTTP request cancellation)
	select {
	case downloadSem <- struct{}{}:
		defer func() { <-downloadSem }()
	case <-ctx.Done():
		return ctx.Err()
	}

	log.Printf("batch fetching %d granules via ./bins/vsicurl", len(urls))

	// Pass all URLs as argv[1..N] in one process launch
	cmd := exec.CommandContext(ctx, "./bins/vsicurl", urls...)
	cmd.Env = os.Environ()

	out, err := cmd.CombinedOutput()
	if err != nil {
		log.Printf("batch error: %v | Details: %s", err, string(out))
		return fmt.Errorf("vsicurl batch failed: %w", err)
	}

	if len(out) > 0 {
		log.Printf("output: %s", string(out))
	}
	return nil
}
