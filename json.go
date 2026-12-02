package main

import (
	"context"
	"encoding/json"
	"fmt"
	"io"
	"math"
	"net/http"
	"net/url"
	"sort"
	"strconv"
	"strings"
	"time"
)

const (
	cmrSearchEndpoint = "https://cmr.earthdata.nasa.gov/search/granules.json"
	cmrPageSize       = 2000
	maximumScenes     = 250
)

type Geometry struct {
	Type        string        `json:"type"`
	Coordinates [][][]float64 `json:"coordinates"`
}

type Scene struct {
	Title      string  `json:"title"`
	Tile       string  `json:"tile"`
	Date       string  `json:"date"`
	CloudCover float64 `json:"cloud_cover"`
}

type cmrResponse struct {
	Feed struct {
		Entry []struct {
			Title      string          `json:"title"`
			CloudCover json.RawMessage `json:"cloud_cover"`
		} `json:"entry"`
	} `json:"feed"`
}

type bounds struct {
	minLon float64
	minLat float64
	maxLon float64
	maxLat float64
}

func parseDateRange(value string) (time.Time, time.Time, error) {
	parts := strings.Split(value, " to ")
	if len(parts) != 2 {
		return time.Time{}, time.Time{}, fmt.Errorf("select a start and end date")
	}
	start, err := time.Parse("2006-01-02", parts[0])
	if err != nil {
		return time.Time{}, time.Time{}, fmt.Errorf("invalid start date")
	}
	end, err := time.Parse("2006-01-02", parts[1])
	if err != nil {
		return time.Time{}, time.Time{}, fmt.Errorf("invalid end date")
	}
	if start.After(end) {
		return time.Time{}, time.Time{}, fmt.Errorf("start date must not be after end date")
	}
	if start.Before(time.Date(2016, time.January, 1, 0, 0, 0, 0, time.UTC)) {
		return time.Time{}, time.Time{}, fmt.Errorf("HLS S30 v2.0 data starts in 2016")
	}
	today := time.Now().UTC()
	today = time.Date(today.Year(), today.Month(), today.Day(), 0, 0, 0, 0, time.UTC)
	if end.After(today) {
		return time.Time{}, time.Time{}, fmt.Errorf("end date cannot be in the future")
	}
	return start, end, nil
}

func geometryBounds(geometry Geometry) (bounds, error) {
	if geometry.Type != "Polygon" || len(geometry.Coordinates) != 1 {
		return bounds{}, fmt.Errorf("draw one rectangular polygon")
	}
	ring := geometry.Coordinates[0]
	if len(ring) != 5 {
		return bounds{}, fmt.Errorf("rectangle must have five closed coordinates")
	}

	var result bounds
	result.minLon, result.maxLon = math.Inf(1), math.Inf(-1)
	result.minLat, result.maxLat = math.Inf(1), math.Inf(-1)
	for _, point := range ring {
		if len(point) < 2 || math.IsNaN(point[0]) || math.IsNaN(point[1]) ||
			math.IsInf(point[0], 0) || math.IsInf(point[1], 0) ||
			point[0] < -180 || point[0] > 180 || point[1] < -90 || point[1] > 90 {
			return bounds{}, fmt.Errorf("rectangle coordinates must be valid longitude/latitude pairs")
		}
		result.minLon = math.Min(result.minLon, point[0])
		result.maxLon = math.Max(result.maxLon, point[0])
		result.minLat = math.Min(result.minLat, point[1])
		result.maxLat = math.Max(result.maxLat, point[1])
	}
	first, last := ring[0], ring[len(ring)-1]
	if math.Abs(first[0]-last[0]) > 1e-10 || math.Abs(first[1]-last[1]) > 1e-10 ||
		result.minLon == result.maxLon || result.minLat == result.maxLat {
		return bounds{}, fmt.Errorf("rectangle ring must be closed and have area")
	}
	corners := [4]bool{}
	for i := 0; i < 4; i++ {
		point, next := ring[i], ring[i+1]
		sameLon := math.Abs(point[0]-next[0]) <= 1e-10
		sameLat := math.Abs(point[1]-next[1]) <= 1e-10
		if sameLon == sameLat {
			return bounds{}, fmt.Errorf("AOI edges must form an axis-aligned rectangle")
		}
		switch {
		case math.Abs(point[0]-result.minLon) <= 1e-10 &&
			math.Abs(point[1]-result.minLat) <= 1e-10:
			corners[0] = true
		case math.Abs(point[0]-result.minLon) <= 1e-10 &&
			math.Abs(point[1]-result.maxLat) <= 1e-10:
			corners[1] = true
		case math.Abs(point[0]-result.maxLon) <= 1e-10 &&
			math.Abs(point[1]-result.minLat) <= 1e-10:
			corners[2] = true
		case math.Abs(point[0]-result.maxLon) <= 1e-10 &&
			math.Abs(point[1]-result.maxLat) <= 1e-10:
			corners[3] = true
		default:
			return bounds{}, fmt.Errorf("AOI corners must describe a rectangle")
		}
	}
	for _, present := range corners {
		if !present {
			return bounds{}, fmt.Errorf("AOI must include each rectangle corner")
		}
	}
	return result, nil
}

func parseSceneTitle(title string) (Scene, error) {
	parts := strings.Split(title, ".")
	if len(parts) < 4 || parts[0] != "HLS" || parts[1] != "S30" ||
		len(parts[2]) != 6 || len(parts[3]) < 8 || parts[3][7] != 'T' {
		return Scene{}, fmt.Errorf("unexpected HLS S30 scene title")
	}
	year, err := strconv.Atoi(parts[3][:4])
	if err != nil {
		return Scene{}, fmt.Errorf("invalid scene year")
	}
	dayOfYear, err := strconv.Atoi(parts[3][4:7])
	if err != nil || dayOfYear < 1 {
		return Scene{}, fmt.Errorf("invalid scene day of year")
	}
	firstDay := time.Date(year, time.January, 1, 0, 0, 0, 0, time.UTC)
	date := firstDay.AddDate(0, 0, dayOfYear-1)
	if date.Year() != year {
		return Scene{}, fmt.Errorf("scene day of year is outside its year")
	}
	return Scene{Title: title, Tile: parts[2], Date: date.Format("2006-01-02")}, nil
}

func parseCloudCover(value json.RawMessage) float64 {
	if len(value) == 0 || string(value) == "null" {
		return 100
	}
	var text string
	if err := json.Unmarshal(value, &text); err == nil {
		value = []byte(text)
	}
	cloud, err := strconv.ParseFloat(string(value), 64)
	if err != nil || math.IsNaN(cloud) || math.IsInf(cloud, 0) || cloud < 0 || cloud > 100 {
		return 100
	}
	return cloud
}

func findMonthlyScenes(ctx context.Context, client *http.Client, endpoint string,
	geometry Geometry, startDate, endDate string) ([]Scene, error) {
	candidates, err := findGranules(ctx, client, endpoint, geometry, startDate, endDate)
	if err != nil {
		return nil, err
	}
	scenes := chooseMonthlyScenes(candidates)
	if len(scenes) > maximumScenes {
		return nil, fmt.Errorf("scene selection returned %d scenes; maximum is %d",
			len(scenes), maximumScenes)
	}
	return scenes, nil
}

func findGranules(ctx context.Context, client *http.Client, endpoint string,
	geometry Geometry, startDate, endDate string) ([]Scene, error) {
	area, err := geometryBounds(geometry)
	if err != nil {
		return nil, err
	}
	start, err := time.Parse("2006-01-02", startDate)
	if err != nil {
		return nil, fmt.Errorf("invalid start date")
	}
	end, err := time.Parse("2006-01-02", endDate)
	if err != nil {
		return nil, fmt.Errorf("invalid end date")
	}
	if start.After(end) {
		return nil, fmt.Errorf("start date must not be after end date")
	}

	var candidates []Scene
	for page := 1; ; page++ {
		query := url.Values{
			"short_name": {"HLSS30"},
			"version":    {"2.0"},
			"bounding_box": {fmt.Sprintf("%.8f,%.8f,%.8f,%.8f",
				area.minLon, area.minLat, area.maxLon, area.maxLat)},
			"temporal":  {startDate + "T00:00:00Z," + endDate + "T23:59:59Z"},
			"page_size": {strconv.Itoa(cmrPageSize)},
			"page_num":  {strconv.Itoa(page)},
		}
		request, err := http.NewRequestWithContext(ctx, http.MethodGet,
			endpoint+"?"+query.Encode(), nil)
		if err != nil {
			return nil, fmt.Errorf("could not create CMR request")
		}
		response, err := client.Do(request)
		if err != nil {
			return nil, fmt.Errorf("CMR scene search failed: %w", err)
		}
		body, readErr := io.ReadAll(io.LimitReader(response.Body, 32<<20))
		response.Body.Close()
		if readErr != nil {
			return nil, fmt.Errorf("could not read CMR response: %w", readErr)
		}
		if response.StatusCode != http.StatusOK {
			return nil, fmt.Errorf("CMR returned HTTP %d", response.StatusCode)
		}
		var result cmrResponse
		if err := json.Unmarshal(body, &result); err != nil {
			return nil, fmt.Errorf("could not decode CMR response: %w", err)
		}
		for _, entry := range result.Feed.Entry {
			scene, err := parseSceneTitle(entry.Title)
			if err != nil || scene.Date < startDate || scene.Date > endDate {
				continue
			}
			scene.CloudCover = parseCloudCover(entry.CloudCover)
			candidates = append(candidates, scene)
		}
		if len(result.Feed.Entry) < cmrPageSize {
			break
		}
		if page >= 100 {
			return nil, fmt.Errorf("CMR returned too many pages; narrow the AOI or date range")
		}
	}

	if len(candidates) == 0 {
		return nil, fmt.Errorf("CMR found no HLS S30 scenes for the AOI and date range")
	}
	sort.Slice(candidates, func(i, j int) bool {
		if candidates[i].Date != candidates[j].Date {
			return candidates[i].Date < candidates[j].Date
		}
		if candidates[i].Tile != candidates[j].Tile {
			return candidates[i].Tile < candidates[j].Tile
		}
		return candidates[i].Title < candidates[j].Title
	})
	return candidates, nil
}

func chooseMonthlyScenes(candidates []Scene) []Scene {
	best := make(map[string]Scene)
	for _, candidate := range candidates {
		if len(candidate.Date) < 7 || candidate.Tile == "" {
			continue
		}
		key := candidate.Date[:7] + "|" + candidate.Tile
		current, exists := best[key]
		if !exists || candidate.CloudCover < current.CloudCover ||
			(candidate.CloudCover == current.CloudCover && candidate.Title < current.Title) {
			best[key] = candidate
		}
	}
	scenes := make([]Scene, 0, len(best))
	for _, scene := range best {
		scenes = append(scenes, scene)
	}
	sort.Slice(scenes, func(i, j int) bool {
		if scenes[i].Date != scenes[j].Date {
			return scenes[i].Date < scenes[j].Date
		}
		return scenes[i].Tile < scenes[j].Tile
	})
	return scenes
}
