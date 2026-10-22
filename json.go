package main

import (
	"encoding/json"
	"fmt"
	"io"
	"net/http"
	// "os"
	// "os/exec"
	"strconv"
)
type CMRResponse struct {
	Feed struct {
		Entry []struct {
			Title      string `json:"title"`
			CloudCover string `json:"cloud_cover"`
		} `json:"entry"`
	} `json:"feed"`
}




func fromYear(year_int int) []string {

	year := strconv.Itoa(year_int)
	months := []struct {
		Name  string
		Start string
		End   string
	}{
		{"April", "04-01", "04-30"},
		{"May", "05-01", "05-31"},
		{"June", "06-01", "06-30"},
		{"July", "07-01", "07-31"},
	}

	var urls []string 
	for _, m := range months {
		fmt.Printf("\n=== Fetching best tile for %s %s ===\n", m.Name, year)
		apiURL := fmt.Sprintf(
			"https://cmr.earthdata.nasa.gov/search/granules.json?short_name=HLSS30&readable_granule_name[]=*18STJ*&options[readable_granule_name][pattern]=true&temporal=%s-%sT00:00:00Z,%s-%sT23:59:59Z",
			year, m.Start, year, m.End,
		)
		baseURL, err := getBestBaseURL(apiURL)
		if err != nil {
			fmt.Printf("Error finding tile for %s: %v\n", m.Name, err)
			continue
		}
		urls = append(urls, baseURL)
		fmt.Printf("Launching vsicurl for: %s\n", baseURL)

		// cmd := exec.Command("./vsiurl", baseURL)
		// cmd.Stdout = os.Stdout
		// cmd.Stderr = os.Stderr
		// err = cmd.Run()
		// if err != nil {
		// 	fmt.Printf("C++ program exited with error: %v\n", err)
		// }
	}
	
	fmt.Println("\nFinished all months.")
	return urls
}
// func maain() {
// 	// if len(os.Args) < 2 {
// 	// 	fmt.Println("Usage: go run main.go <YEAR>")
// 	// 	fmt.Println("Example: go run main.go 2022")
// 	// 	os.Exit(1)
// 	// }
// 	// year := os.Args[1]
//
// 	months := []struct {
// 		Name  string
// 		Start string
// 		End   string
// 	}{
// 		{"April", "04-01", "04-30"},
// 		{"May", "05-01", "05-31"},
// 		{"June", "06-01", "06-30"},
// 		{"July", "07-01", "07-31"},
// 	}
//
// 	for _, m := range months {
// 		fmt.Printf("\n=== Fetching best tile for %s %s ===\n", m.Name, year)
// 		apiURL := fmt.Sprintf(
// 			"https://cmr.earthdata.nasa.gov/search/granules.json?short_name=HLSS30&readable_granule_name[]=*18STJ*&options[readable_granule_name][pattern]=true&temporal=%s-%sT00:00:00Z,%s-%sT23:59:59Z",
// 			year, m.Start, year, m.End,
// 		)
//
// 		baseURL, err := getBestBaseURL(apiURL)
// 		if err != nil {
// 			fmt.Printf("Error finding tile for %s: %v\n", m.Name, err)
// 			continue
// 		}
//
// 		fmt.Printf("Launching vsicurl for: %s\n", baseURL)
//
// 		// // Execute the C++ program
// 		// cmd := exec.Command("./vsicurl", baseURL)
// 		//
// 		// // Map the C++ output to Go's console so you can still see GDAL prints
// 		// cmd.Stdout = os.Stdout
// 		// cmd.Stderr = os.Stderr
// 		//
// 		// // Run blocks until the SDL window is closed by the user
// 		// err = cmd.Run()
// 		// if err != nil {
// 		// 	fmt.Printf("C++ program exited with error: %v\n", err)
// 		// }
// 	}
//
// 	fmt.Println("\nFinished all months.")
// }
func getBestBaseURL(apiURL string) (string, error) {
	resp, err := http.Get(apiURL)
	if err != nil {
		return "", fmt.Errorf("failed to make HTTP request: %w", err)
	}
	defer resp.Body.Close()

	body, _ := io.ReadAll(resp.Body)

	var cmrData CMRResponse
	if err := json.Unmarshal(body, &cmrData); err != nil {
		return "", fmt.Errorf("failed to parse JSON: %w", err)
	}

	if len(cmrData.Feed.Entry) == 0 {
		return "", fmt.Errorf("no tiles found for this date range")
	}

	bestTitle := ""
	lowestClouds := 101.0 // Cloud cover is a percentage 0-100

	// Loop through all entries and find the one with the least cloud cover
	for _, entry := range cmrData.Feed.Entry {
		clouds, err := strconv.ParseFloat(entry.CloudCover, 64)
		if err != nil {
			continue
		}
		
		if clouds < lowestClouds {
			lowestClouds = clouds
			bestTitle = entry.Title
		}
	}

	if bestTitle == "" {
		return "", fmt.Errorf("could not determine lowest cloud cover")
	}

	fmt.Printf("Selected %s (Cloud Cover: %.2f%%)\n", bestTitle, lowestClouds)

	// Format into the vsicurl base string your C++ code expects
	baseURL := fmt.Sprintf("/vsicurl/https://data.lpdaac.earthdatacloud.nasa.gov/lp-prod-protected/HLSS30.020/%s/%s.", bestTitle, bestTitle)
	
	return baseURL, nil
}
