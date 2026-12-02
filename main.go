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
	"path/filepath"
	"runtime"
	"time"
)

var analysisSem = make(chan struct{}, 2)
var cmrEndpoint = cmrSearchEndpoint
var webJobRoot = filepath.Join("out_cache", "web-ndvi")
var ndviWorkerInvoker = invokeNDVIWorker

var templates = template.Must(template.ParseFiles("templates/index.html"))

type workerSceneResult struct {
	Title       string   `json:"title"`
	Tile        string   `json:"tile"`
	Date        string   `json:"date"`
	CloudCover  float64  `json:"cloud_cover"`
	Status      string   `json:"status"`
	Output      string   `json:"output"`
	ValidPixels *uint64  `json:"valid_pixels"`
	MeanNDVI    *float64 `json:"mean_ndvi"`
	MinNDVI     *float64 `json:"min_ndvi"`
	MaxNDVI     *float64 `json:"max_ndvi"`
	Error       *string  `json:"error"`
}

type analysisResponse struct {
	StartDate string              `json:"start_date"`
	EndDate   string              `json:"end_date"`
	Selected  int                 `json:"selected"`
	Succeeded int                 `json:"succeeded"`
	Failed    int                 `json:"failed"`
	Scenes    []workerSceneResult `json:"scenes"`
}

type apiError struct {
	Error string `json:"error"`
}

type sceneManifest struct {
	Scenes []Scene `json:"scenes"`
}

func main() {
	fs := http.FileServer(http.Dir("templates"))
	http.Handle("/templates/", http.StripPrefix("/templates/", fs))
	http.HandleFunc("/", handleHome)
	http.HandleFunc("/api/submit-gis", handleSendMessage)

	server := &http.Server{
		Addr:              ":8080",
		ReadHeaderTimeout: 10 * time.Second,
	}
	fmt.Println("Server starting on http://localhost:8080...")
	if err := server.ListenAndServe(); err != nil && err != http.ErrServerClosed {
		log.Fatal(err)
	}
}

func handleHome(w http.ResponseWriter, r *http.Request) {
	if r.URL.Path != "/" {
		http.NotFound(w, r)
		return
	}
	if err := templates.ExecuteTemplate(w, "index.html", nil); err != nil {
		http.Error(w, "Could not render the application page", http.StatusInternalServerError)
	}
}

func handleSendMessage(w http.ResponseWriter, r *http.Request) {
	if r.Method != http.MethodPost {
		writeAPIError(w, http.StatusMethodNotAllowed, "POST is required")
		return
	}
	if err := r.ParseMultipartForm(32 << 20); err != nil && err != http.ErrNotMultipart {
		writeAPIError(w, http.StatusBadRequest, "Could not parse form data")
		return
	}

	var geometry Geometry
	if err := json.Unmarshal([]byte(r.FormValue("geometry")), &geometry); err != nil {
		writeAPIError(w, http.StatusBadRequest,
			"Choose the rectangle tool and click two opposite corners before submitting")
		return
	}
	if _, err := geometryBounds(geometry); err != nil {
		writeAPIError(w, http.StatusBadRequest, err.Error())
		return
	}
	start, end, err := parseDateRange(r.FormValue("date_range"))
	if err != nil {
		writeAPIError(w, http.StatusBadRequest, err.Error())
		return
	}
	if selectionMode := r.FormValue("granule_mode"); selectionMode != "" && selectionMode != "monthly" {
		writeAPIError(w, http.StatusBadRequest,
			"Only monthly lowest-cloud scene selection is supported")
		return
	}

	select {
	case analysisSem <- struct{}{}:
		defer func() { <-analysisSem }()
	case <-r.Context().Done():
		writeAPIError(w, http.StatusRequestTimeout, "Request was cancelled")
		return
	}

	client := &http.Client{Timeout: 90 * time.Second}
	scenes, err := findMonthlyScenes(
		r.Context(), client, cmrEndpoint, geometry,
		start.Format("2006-01-02"), end.Format("2006-01-02"))
	if err != nil {
		writeAPIError(w, http.StatusBadGateway, err.Error())
		return
	}

	result, err := runAnalysisWorker(r.Context(), geometry, scenes, start, end)
	if err != nil {
		log.Printf("NDVI worker failed: %v", err)
		writeAPIError(w, http.StatusInternalServerError,
			"NDVI processing failed. Check the server output and Earthdata configuration.")
		return
	}
	writeJSON(w, http.StatusOK, result)
}

func runAnalysisWorker(ctx context.Context, geometry Geometry, scenes []Scene,
	start, end time.Time) (analysisResponse, error) {
	if err := os.MkdirAll(webJobRoot, 0o755); err != nil {
		return analysisResponse{}, fmt.Errorf("create job directory: %w", err)
	}
	jobDir, err := os.MkdirTemp(webJobRoot, "run-")
	if err != nil {
		return analysisResponse{}, fmt.Errorf("create job workspace: %w", err)
	}

	aoiPath := filepath.Join(jobDir, "aoi.geojson")
	manifestPath := filepath.Join(jobDir, "scenes.json")
	outputDir := filepath.Join(jobDir, "results")
	if err := writeJSONFile(aoiPath, geometry); err != nil {
		return analysisResponse{}, fmt.Errorf("write AOI: %w", err)
	}
	if err := writeJSONFile(manifestPath, sceneManifest{Scenes: scenes}); err != nil {
		return analysisResponse{}, fmt.Errorf("write scene manifest: %w", err)
	}

	if err := ndviWorkerInvoker(ctx, aoiPath, manifestPath, outputDir); err != nil {
		return analysisResponse{}, err
	}
	resultBytes, err := os.ReadFile(filepath.Join(outputDir, "results.json"))
	if err != nil {
		return analysisResponse{}, fmt.Errorf("read worker results: %w", err)
	}
	var result struct {
		Scenes []workerSceneResult `json:"scenes"`
	}
	if err := json.Unmarshal(resultBytes, &result); err != nil {
		return analysisResponse{}, fmt.Errorf("decode worker results: %w", err)
	}
	if len(result.Scenes) != len(scenes) {
		return analysisResponse{}, fmt.Errorf("worker returned %d results for %d scenes",
			len(result.Scenes), len(scenes))
	}

	response := analysisResponse{
		StartDate: start.Format("2006-01-02"),
		EndDate:   end.Format("2006-01-02"),
		Selected:  len(scenes),
		Scenes:    result.Scenes,
	}
	for _, scene := range result.Scenes {
		if scene.Status == "ok" {
			response.Succeeded++
		} else {
			response.Failed++
		}
	}
	return response, nil
}

func invokeNDVIWorker(ctx context.Context, aoiPath, manifestPath, outputDir string) error {
	workerPath := os.Getenv("NDVI_WORKER_PATH")
	if workerPath == "" {
		name := "ndvi-worker"
		if runtime.GOOS == "windows" {
			name += ".exe"
		}
		workerPath = filepath.Join("bins", name)
	}
	workerPath, err := filepath.Abs(workerPath)
	if err != nil {
		return fmt.Errorf("resolve worker path: %w", err)
	}
	cmd := exec.CommandContext(ctx, workerPath,
		"--aoi", aoiPath,
		"--manifest", manifestPath,
		"--output", outputDir)
	cmd.Env = os.Environ()
	if err := cmd.Run(); err != nil {
		return fmt.Errorf("worker process returned an error: %w", err)
	}
	return nil
}

func writeJSONFile(path string, value any) error {
	file, err := os.Create(path)
	if err != nil {
		return err
	}
	defer file.Close()
	if err := json.NewEncoder(file).Encode(value); err != nil {
		return err
	}
	return file.Sync()
}

func writeJSON(w http.ResponseWriter, status int, value any) {
	w.Header().Set("Content-Type", "application/json; charset=utf-8")
	w.WriteHeader(status)
	if err := json.NewEncoder(w).Encode(value); err != nil {
		log.Printf("write API response: %v", err)
	}
}

func writeAPIError(w http.ResponseWriter, status int, message string) {
	writeJSON(w, status, apiError{Error: message})
}
