package main

import (
	"context"
	"encoding/json"
	"mime/multipart"
	"net/http"
	"net/http/httptest"
	"net/url"
	"os"
	"path/filepath"
	"strings"
	"testing"
)

func TestParseDateRange(t *testing.T) {
	start, end, err := parseDateRange("2025-01-01 to 2025-06-30")
	if err != nil {
		t.Fatal(err)
	}
	if start.Format("2006-01-02") != "2025-01-01" ||
		end.Format("2006-01-02") != "2025-06-30" {
		t.Fatalf("unexpected parsed range: %s to %s", start, end)
	}

	for _, invalid := range []string{
		"2025",
		"2025-06-30 to 2025-01-01",
		"2015-12-31 to 2016-01-01",
	} {
		if _, _, err := parseDateRange(invalid); err == nil {
			t.Errorf("parseDateRange(%q) unexpectedly succeeded", invalid)
		}
	}
}

func TestGeometryBounds(t *testing.T) {
	rectangle := Geometry{
		Type: "Polygon",
		Coordinates: [][][]float64{{
			{-76.7, 39.2}, {-76.7, 39.3}, {-76.6, 39.3},
			{-76.6, 39.2}, {-76.7, 39.2},
		}},
	}
	got, err := geometryBounds(rectangle)
	if err != nil {
		t.Fatal(err)
	}
	if got.minLon != -76.7 || got.minLat != 39.2 ||
		got.maxLon != -76.6 || got.maxLat != 39.3 {
		t.Fatalf("unexpected bounds: %+v", got)
	}

	rectangle.Coordinates[0][4][0] = -76.5
	if _, err := geometryBounds(rectangle); err == nil {
		t.Fatal("expected an unclosed rectangle to fail validation")
	}
}

func TestHandleSendMessageUsesGoScenesAndReturnsWorkerResults(t *testing.T) {
	cmr := httptest.NewServer(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		w.Header().Set("Content-Type", "application/json")
		_, _ = w.Write([]byte(`{"feed":{"entry":[
			{"title":"HLS.S30.T18SUJ.2025009T155539.v2.0","cloud_cover":0}
		]}}`))
	}))
	defer cmr.Close()

	oldEndpoint, oldJobRoot, oldInvoker := cmrEndpoint, webJobRoot, ndviWorkerInvoker
	cmrEndpoint = cmr.URL
	webJobRoot = t.TempDir()
	ndviWorkerInvoker = func(_ context.Context, aoiPath, manifestPath, outputDir string) error {
		var submitted Geometry
		aoiBytes, err := os.ReadFile(aoiPath)
		if err != nil {
			return err
		}
		if err := json.Unmarshal(aoiBytes, &submitted); err != nil || submitted.Type != "Polygon" {
			t.Fatalf("worker received invalid AOI: %v", err)
		}
		var manifest sceneManifest
		manifestBytes, err := os.ReadFile(manifestPath)
		if err != nil {
			return err
		}
		if err := json.Unmarshal(manifestBytes, &manifest); err != nil {
			return err
		}
		if len(manifest.Scenes) != 1 ||
			manifest.Scenes[0].Title != "HLS.S30.T18SUJ.2025009T155539.v2.0" {
			t.Fatalf("worker received unexpected manifest: %+v", manifest)
		}
		if err := os.MkdirAll(outputDir, 0o755); err != nil {
			return err
		}
		return os.WriteFile(filepath.Join(outputDir, "results.json"), []byte(
			`{"scenes":[{"title":"HLS.S30.T18SUJ.2025009T155539.v2.0",`+
				`"tile":"T18SUJ","date":"2025-01-09","cloud_cover":0,`+
				`"status":"ok","output":"scene.NDVI.tif","valid_pixels":42,`+
				`"mean_ndvi":0.4,"min_ndvi":0.2,"max_ndvi":0.7,"error":null}]}`), 0o600)
	}
	t.Cleanup(func() {
		cmrEndpoint, webJobRoot, ndviWorkerInvoker = oldEndpoint, oldJobRoot, oldInvoker
	})

	geometry := Geometry{
		Type: "Polygon",
		Coordinates: [][][]float64{{
			{-76.7, 39.2}, {-76.7, 39.3}, {-76.6, 39.3},
			{-76.6, 39.2}, {-76.7, 39.2},
		}},
	}
	geometryJSON, err := json.Marshal(geometry)
	if err != nil {
		t.Fatal(err)
	}
	for _, contentType := range []string{
		"application/x-www-form-urlencoded",
		"multipart/form-data",
	} {
		t.Run(contentType, func(t *testing.T) {
			form := url.Values{
				"geometry":   {string(geometryJSON)},
				"date_range": {"2025-01-01 to 2025-01-31"},
			}
			var body strings.Builder
			request := httptest.NewRequest(http.MethodPost, "/api/submit-gis", nil)
			if contentType == "multipart/form-data" {
				writer := multipart.NewWriter(&body)
				for key, values := range form {
					for _, value := range values {
						if err := writer.WriteField(key, value); err != nil {
							t.Fatal(err)
						}
					}
				}
				if err := writer.Close(); err != nil {
					t.Fatal(err)
				}
				request = httptest.NewRequest(http.MethodPost, "/api/submit-gis",
					strings.NewReader(body.String()))
				request.Header.Set("Content-Type", writer.FormDataContentType())
			} else {
				request = httptest.NewRequest(http.MethodPost, "/api/submit-gis",
					strings.NewReader(form.Encode()))
				request.Header.Set("Content-Type", contentType)
			}

			response := httptest.NewRecorder()
			handleSendMessage(response, request)
			if response.Code != http.StatusOK {
				t.Fatalf("handler returned %d: %s", response.Code, response.Body.String())
			}
			var result analysisResponse
			if err := json.Unmarshal(response.Body.Bytes(), &result); err != nil {
				t.Fatal(err)
			}
			if result.Selected != 1 || result.Succeeded != 1 || result.Failed != 0 ||
				len(result.Scenes) != 1 || result.Scenes[0].MeanNDVI == nil ||
				*result.Scenes[0].MeanNDVI != 0.4 {
				t.Fatalf("unexpected API response: %+v", result)
			}
		})
	}
}

func TestHandleSendMessageRejectsAllGranulesMode(t *testing.T) {
	geometry := Geometry{
		Type: "Polygon",
		Coordinates: [][][]float64{{
			{-76.7, 39.2}, {-76.7, 39.3}, {-76.6, 39.3},
			{-76.6, 39.2}, {-76.7, 39.2},
		}},
	}
	geometryJSON, err := json.Marshal(geometry)
	if err != nil {
		t.Fatal(err)
	}
	form := url.Values{
		"geometry":     {string(geometryJSON)},
		"date_range":   {"2025-01-01 to 2025-01-31"},
		"granule_mode": {"all"},
	}
	request := httptest.NewRequest(http.MethodPost, "/api/submit-gis",
		strings.NewReader(form.Encode()))
	request.Header.Set("Content-Type", "application/x-www-form-urlencoded")

	response := httptest.NewRecorder()
	handleSendMessage(response, request)
	if response.Code != http.StatusBadRequest {
		t.Fatalf("handler returned %d, want %d", response.Code, http.StatusBadRequest)
	}
}

func TestSceneSelectionUsesAOIDateRangeAndCloudCover(t *testing.T) {
	server := httptest.NewServer(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		query := r.URL.Query()
		if query.Get("short_name") != "HLSS30" ||
			query.Get("version") != "2.0" ||
			query.Get("temporal") != "2025-01-01T00:00:00Z,2025-01-31T23:59:59Z" ||
			query.Get("bounding_box") != "-76.70000000,39.20000000,-76.60000000,39.30000000" {
			t.Errorf("unexpected CMR query: %v", query)
		}
		w.Header().Set("Content-Type", "application/json")
		_, _ = w.Write([]byte(`{"feed":{"entry":[
			{"title":"HLS.S30.T18SUJ.2025009T155539.v2.0","cloud_cover":"4"},
			{"title":"HLS.S30.T18SUJ.2025011T155539.v2.0","cloud_cover":0},
			{"title":"HLS.S30.T18SUK.2025010T155539.v2.0","cloud_cover":2},
			{"title":"HLS.S30.T18SUJ.2025032T155539.v2.0","cloud_cover":0}
		]}}`))
	}))
	defer server.Close()

	geometry := Geometry{
		Type: "Polygon",
		Coordinates: [][][]float64{{
			{-76.7, 39.2}, {-76.7, 39.3}, {-76.6, 39.3},
			{-76.6, 39.2}, {-76.7, 39.2},
		}},
	}
	scenes, err := findMonthlyScenes(context.Background(), server.Client(),
		server.URL, geometry, "2025-01-01", "2025-01-31")
	if err != nil {
		t.Fatal(err)
	}
	if len(scenes) != 2 {
		t.Fatalf("got %d selected scenes, want 2", len(scenes))
	}
	if scenes[0].Tile != "T18SUK" || scenes[0].Date != "2025-01-10" {
		t.Fatalf("unexpected first chronological scene: %+v", scenes[0])
	}
	if scenes[1].Title != "HLS.S30.T18SUJ.2025011T155539.v2.0" ||
		scenes[1].Date != "2025-01-11" || scenes[1].CloudCover != 0 {
		t.Fatalf("unexpected lowest-cloud scene: %+v", scenes[1])
	}

}
