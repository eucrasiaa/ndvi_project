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

		
		w.WriteHeader(http.StatusBadRequest)
		w.Write([]byte("Invalid Geometry passed :<  "))
		return
	}
	for _,item := range geo.Coordinates{
		fmt.Println(item);
	}
	// numPoints := len(geo.Coordinates[0]) 
	// if numPoints > 6 {
	//    http.Error(w, "Geometry exceeds 5 vertices", http.StatusBadRequest)
	//    return
	// }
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

	// w.WriteHeader(http.StatusOK)
	w.WriteHeader(http.StatusAccepted)
	w.Write([]byte("Data successfully parsed!!!  "))
	


	urls := fromYear(justYear, fullMGRS[0:5])
	// urls := fromYear(date, fullMGRS[0:5])


	var wg sync.WaitGroup

	for _, cmdStr := range urls {
		wg.Add(1)
		go func(c string) {
			defer wg.Done()
			log.Printf("attempting: ./bins/vsdiurl %s", c)	
			cmd := exec.Command("./bins/vsdiurl", c)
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
	log.Println("All done :)\n\n")
	//
	// w.Write([]byte("Execute done!  "))
}

