import axios from "axios";

/** Axios instance for the BUILD-CHECK backend API (Phase 2: health only). */
export const apiClient = axios.create({
  baseURL: import.meta.env.VITE_API_BASE_URL ?? "http://localhost:8000/api/v1",
  timeout: 5000,
});

export interface HealthResponse {
  app: string;
  status: string;
  version: string;
}

export async function getHealth(): Promise<HealthResponse> {
  const response = await apiClient.get<HealthResponse>("/health");
  return response.data;
}
