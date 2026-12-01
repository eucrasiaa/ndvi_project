package main

import (
	"encoding/json"
	"fmt"
	"io"
	"net/http"
	"strings"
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




func fromYear(year_int int, tile string) []string {
	fmt.Printf("%s", tile)
	year := strconv.Itoa(year_int)
	months := []struct {
		Name  string
		Start string
		End   string
	}{
		{"March", "03-01", "03-31"},
		{"April", "04-01", "04-30"},
		{"May", "05-01", "05-31"},
		{"June", "06-01", "06-30"},
		{"July", "07-01", "07-31"},
		{"August", "08-01", "08-31"}, // i love my days of hte mopnth!!!
		{"September", "09-01", "09-30"},
	}

	var urls []string 
	for _, m := range months {
		fmt.Printf("\n querying best tile for %s %s: \n", m.Name, year)

		apiURL := fmt.Sprintf(
			"https://cmr.earthdata.nasa.gov/search/granules.json?short_name=HLSS30&readable_granule_name[]=*%s*&options[readable_granule_name][pattern]=true&temporal=%s-%sT00:00:00Z,%s-%sT23:59:59Z",
			tile, year, m.Start, year, m.End,
		)
		fmt.Print("--- url: ", apiURL, "-----\n")
		// apiURL := fmt.Sprintf(
		// 	"https://cmr.earthdata.nasa.gov/search/granules.json?short_name=HLSS30&readable_granule_name[]=*18STJ*&options[readable_granule_name][pattern]=true&temporal=%s-%sT00:00:00Z,%s-%sT23:59:59Z",
		// 	year, m.Start, year, m.End,
		// )
		baseURL, err := getBestBaseURL(apiURL, tile)
		if err != nil {
			fmt.Printf("??error for ?? %s: %v\n", m.Name, err)
			continue
		}
		urls = append(urls, baseURL)
		fmt.Printf("here: for: %s\n", baseURL)
	}
	
	fmt.Println("\njson chunk done!")
	return urls
}
func getBestBaseURL(apiURL string, targetTile string) (string, error) {
	resp, err := http.Get(apiURL)
	if err != nil {
		return "", fmt.Errorf("failed to make request: %w", err)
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
	lowestClouds := 101.0 // close enough to a STD::LIMITS::MAXINT cause it only goes to 100
	for _, entry := range cmrData.Feed.Entry {

		if !strings.Contains(entry.Title, targetTile) {
			continue
		}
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
		return "", fmt.Errorf("none ended up finding? check query for big")
	}

	fmt.Printf("picked %s  where cloud cover is %.2f%%)\n", bestTitle, lowestClouds)
	baseURL := fmt.Sprintf("/vsicurl/https://data.lpdaac.earthdatacloud.nasa.gov/lp-prod-protected/HLSS30.020/%s/%s.", bestTitle, bestTitle)
	
	return baseURL, nil
}
