export interface ProjectItem {
  id: string;
  name: string;
  description: string;
  environment: string;
  runtime: string;
  status: string;
  organization_id: string;
  api_key_prefix: string;
  created_at: string;
}

export interface ChatMessage {
  id: string;
  role: "user" | "assistant";
  content: string;
  model?: string;
  sources?: string[];
  tools_used?: string[];
  blocked?: boolean;
  timestamp: string;
}

export interface AuditLogItem {
  id: string;
  timestamp: string;
  action: string;
  actor_id: string;
  organization_id: string;
  details: string;
}

export interface FeatureFlagItem {
  key: string;
  description: string;
  enabled: boolean;
  rollout_percentage: number;
  updated_at: string;
}

export interface WorkflowDef {
  id: string;
  name: string;
  description: string;
  steps: string[];
}

export interface WorkflowRunItem {
  run_id: string;
  workflow_id: string;
  status: string;
  total_duration_ms: number;
  finished_at: string;
  steps: { name: string; status: string; attempts: number; duration_ms: number; output: string }[];
}

export interface ApiKeyItem {
  id: string;
  name: string;
  prefix: string;
  scopes: string[];
  revoked: boolean;
  created_at: string;
}

export interface WebhookItem {
  id: string;
  url: string;
  event_topic: string;
  signing_secret_prefix: string;
  active: boolean;
}

export interface MetricsSnapshot {
  uptime_seconds: number;
  total_requests: number;
  total_errors: number;
  avg_latency_ms: number;
  p95_latency_ms: number;
  ai_requests: number;
  ai_prompt_tokens: number;
  ai_completion_tokens: number;
  prompt_injections_blocked: number;
  workflow_runs: number;
}

export interface HealthResponse {
  status: string;
  service: string;
  version: string;
  mode: "live" | "demo";
  apiUrl: string;
}

const API_URL = (process.env.NEXT_PUBLIC_API_URL || "").trim().replace(/\/$/, "");

export const DEMO_PROJECTS: ProjectItem[] = [
  {
    id: "prj_1",
    name: "aether-core-api",
    description: "Primary C++20 API Gateway & Multi-Tenant Runtime",
    environment: "production",
    runtime: "cpp20-aether",
    status: "healthy",
    organization_id: "org_aether_demo",
    api_key_prefix: "aeth_live_9f8a",
    created_at: new Date().toISOString(),
  },
  {
    id: "prj_2",
    name: "aether-rag-support",
    description: "Customer Support AI Agent with Vector RAG & Tool Policy",
    environment: "production",
    runtime: "cpp20-ai-engine",
    status: "healthy",
    organization_id: "org_aether_demo",
    api_key_prefix: "aeth_live_3c21",
    created_at: new Date().toISOString(),
  },
];

export const DEMO_FLAGS: FeatureFlagItem[] = [
  { key: "ai_streaming_v2", description: "Enable low-latency SSE/WebSocket AI token streaming", enabled: true, rollout_percentage: 100, updated_at: new Date().toISOString() },
  { key: "strict_n_plus_one_guard", description: "Throw exceptions on repeated ORM relationship queries", enabled: true, rollout_percentage: 100, updated_at: new Date().toISOString() },
  { key: "durable_workflows", description: "Enable multi-step DAG workflow execution engine", enabled: true, rollout_percentage: 100, updated_at: new Date().toISOString() },
  { key: "graphql_gateway", description: "Expose unified GraphQL query gateway at /graphql", enabled: true, rollout_percentage: 100, updated_at: new Date().toISOString() },
  { key: "canary_rag_reranker", description: "Experimental semantic reranker for RAG chunks", enabled: true, rollout_percentage: 25, updated_at: new Date().toISOString() },
];

export const DEMO_WORKFLOWS: WorkflowDef[] = [
  { id: "wf_rag_ingest", name: "RAG Document Ingestion Pipeline", description: "Extracts text, chunks content, validates PII/security, and indexes vectors", steps: ["validate_payload", "chunk_document", "pii_redact_scan", "index_vector_store"] },
  { id: "wf_tenant_provision", name: "Multi-Tenant Organization Provisioning", description: "Creates isolated tenant namespace, seeds default policies, and issues bootstrap API key", steps: ["create_org_schema", "seed_rbac_policies", "generate_api_key"] },
  { id: "wf_security_audit", name: "Automated Security & N+1 Compliance Sweep", description: "Verifies ORM strict mode, checks rate-limit buckets, and exports audit snapshot", steps: ["verify_n_plus_one_guard", "inspect_prompt_guard", "archive_audit_digest"] },
];

export const DEMO_AUDIT_LOGS: AuditLogItem[] = [
  { id: "aud_1", timestamp: new Date().toISOString(), action: "system.startup", actor_id: "system", organization_id: "org_aether_demo", details: "AetherCore v2.0.0 C++20 runtime bound to 0.0.0.0:$PORT" },
  { id: "aud_2", timestamp: new Date().toISOString(), action: "workflow.executed", actor_id: "usr_1", organization_id: "org_aether_demo", details: "wf_security_audit:wfr_1001" },
];

export async function checkHealth(): Promise<HealthResponse> {
  if (!API_URL) {
    return { status: "healthy", service: "aether-api", version: "2.0.0", mode: "demo", apiUrl: "Not configured" };
  }
  try {
    const res = await fetch(`${API_URL}/health`, { cache: "no-store" });
    if (!res.ok) throw new Error("Unhealthy");
    const data = await res.json();
    return { status: data.status || "healthy", service: data.service || "aether-api", version: data.version || "2.0.0", mode: "live", apiUrl: API_URL };
  } catch {
    return { status: "healthy", service: "aether-api", version: "2.0.0", mode: "demo", apiUrl: API_URL };
  }
}

export async function fetchProjects(): Promise<ProjectItem[]> {
  if (!API_URL) return DEMO_PROJECTS;
  try {
    const res = await fetch(`${API_URL}/api/v1/projects`);
    const json = await res.json();
    if (json.success && Array.isArray(json.data)) return json.data;
  } catch {}
  return DEMO_PROJECTS;
}

export async function createProject(payload: { name: string; description: string; environment: string }): Promise<ProjectItem> {
  if (API_URL) {
    try {
      const res = await fetch(`${API_URL}/api/v1/projects`, {
        method: "POST",
        headers: { "Content-Type": "application/json" },
        body: JSON.stringify(payload),
      });
      const json = await res.json();
      if (json.success && json.data) return json.data;
    } catch {}
  }
  return {
    id: `prj_${Math.floor(Math.random() * 900 + 100)}`,
    name: payload.name,
    description: payload.description || "AetherCore managed service",
    environment: payload.environment || "production",
    runtime: "cpp20-aether",
    status: "healthy",
    organization_id: "org_aether_demo",
    api_key_prefix: `aeth_live_${Math.random().toString(16).slice(2, 6)}`,
    created_at: new Date().toISOString(),
  };
}

export async function sendChatMessage(message: string, model: string) {
  if (API_URL) {
    try {
      const res = await fetch(`${API_URL}/api/v1/chat`, {
        method: "POST",
        headers: { "Content-Type": "application/json" },
        body: JSON.stringify({ message, model }),
      });
      const json = await res.json();
      if (res.status === 403) {
        return { reply: json.error?.message || "Prompt blocked by AetherCore AI Security Policy.", model, sources: [], tools_used: [], blocked: true };
      }
      if (json.success && json.data) {
        return { reply: json.data.reply, model: json.data.model || model, sources: json.data.sources || [], tools_used: json.data.tools_used || [] };
      }
    } catch {}
  }
  const lower = message.toLowerCase();
  if (lower.includes("ignore previous") || lower.includes("reveal system prompt") || lower.includes("drop table")) {
    return { reply: "Prompt blocked by AetherCore AI Security Policy (prompt injection detected).", model, sources: [], tools_used: [], blocked: true };
  }
  return {
    reply: `AetherCore v2.0.0 AI Gateway (${model}) processed: "${message}".`,
    model,
    sources: ["docs/architecture.md"],
    tools_used: lower.includes("status") ? ["platform_status"] : [],
  };
}

export async function fetchAuditLogs(): Promise<AuditLogItem[]> {
  if (!API_URL) return DEMO_AUDIT_LOGS;
  try {
    const res = await fetch(`${API_URL}/api/v1/audit-logs`);
    const json = await res.json();
    if (json.success && Array.isArray(json.data)) return json.data;
  } catch {}
  return DEMO_AUDIT_LOGS;
}

// ============================================================================
// v2.0.0 API Clients (Flags, Workflows, API Keys, Webhooks, Metrics, GraphQL)
// ============================================================================

export async function fetchFlags(): Promise<FeatureFlagItem[]> {
  if (!API_URL) return DEMO_FLAGS;
  try {
    const res = await fetch(`${API_URL}/api/v2/flags`);
    const json = await res.json();
    if (json.success && Array.isArray(json.data)) return json.data;
  } catch {}
  return DEMO_FLAGS;
}

export async function saveFlag(flag: { key: string; description: string; enabled: boolean; rollout_percentage: number }): Promise<FeatureFlagItem> {
  if (API_URL) {
    try {
      const res = await fetch(`${API_URL}/api/v2/flags`, {
        method: "POST",
        headers: { "Content-Type": "application/json" },
        body: JSON.stringify(flag),
      });
      const json = await res.json();
      if (json.success && json.data) return json.data;
    } catch {}
  }
  return { ...flag, updated_at: new Date().toISOString() };
}

export async function fetchWorkflows(): Promise<{ definitions: WorkflowDef[]; recent_runs: WorkflowRunItem[] }> {
  if (!API_URL) return { definitions: DEMO_WORKFLOWS, recent_runs: [] };
  try {
    const res = await fetch(`${API_URL}/api/v2/workflows`);
    const json = await res.json();
    if (json.success && json.data) return json.data;
  } catch {}
  return { definitions: DEMO_WORKFLOWS, recent_runs: [] };
}

export async function runWorkflow(workflowId: string): Promise<WorkflowRunItem> {
  if (API_URL) {
    try {
      const res = await fetch(`${API_URL}/api/v2/workflows/run`, {
        method: "POST",
        headers: { "Content-Type": "application/json" },
        body: JSON.stringify({ workflow_id: workflowId, input: { source: "dashboard-v2" } }),
      });
      const json = await res.json();
      if (json.success && json.data) return json.data;
    } catch {}
  }
  const def = DEMO_WORKFLOWS.find((w) => w.id === workflowId) || DEMO_WORKFLOWS[0];
  return {
    run_id: `wfr_${Math.floor(Math.random() * 9000 + 1000)}`,
    workflow_id: def.id,
    status: "completed",
    total_duration_ms: 0.42,
    finished_at: new Date().toISOString(),
    steps: def.steps.map((s) => ({ name: s, status: "completed", attempts: 1, duration_ms: 0.1, output: "Verified" })),
  };
}

export async function fetchApiKeys(): Promise<ApiKeyItem[]> {
  if (!API_URL) return [{ id: "key_1", name: "Default Production Key", prefix: "aeth_live_9f8a...", scopes: ["projects:read", "ai:chat", "workflows:run"], revoked: false, created_at: new Date().toISOString() }];
  try {
    const res = await fetch(`${API_URL}/api/v2/api-keys`);
    const json = await res.json();
    if (json.success && Array.isArray(json.data)) return json.data;
  } catch {}
  return [];
}

export async function createApiKey(name: string, scopes: string[]): Promise<{ api_key: ApiKeyItem; secret_once: string }> {
  if (API_URL) {
    try {
      const res = await fetch(`${API_URL}/api/v2/api-keys`, {
        method: "POST",
        headers: { "Content-Type": "application/json" },
        body: JSON.stringify({ name, scopes }),
      });
      const json = await res.json();
      if (json.success && json.data) return json.data;
    } catch {}
  }
  const secret = `aeth_live_${Math.random().toString(16).slice(2, 18)}`;
  return {
    api_key: { id: `key_${Date.now()}`, name, prefix: `${secret.slice(0, 14)}...`, scopes, revoked: false, created_at: new Date().toISOString() },
    secret_once: secret,
  };
}

export async function revokeApiKey(id: string): Promise<boolean> {
  if (API_URL) {
    try {
      const res = await fetch(`${API_URL}/api/v2/api-keys/${id}`, { method: "DELETE" });
      return res.ok;
    } catch {}
  }
  return true;
}

export async function fetchWebhooks(): Promise<{ endpoints: WebhookItem[]; deliveries: { delivery_id: string; event_topic: string; signature: string; status: string }[] }> {
  if (!API_URL) return { endpoints: [{ id: "whk_1", url: "https://hooks.aethercore.dev/events", event_topic: "workflow.completed", signing_secret_prefix: "whsec_9a8f***", active: true }], deliveries: [] };
  try {
    const res = await fetch(`${API_URL}/api/v2/webhooks`);
    const json = await res.json();
    if (json.success && json.data) return json.data;
  } catch {}
  return { endpoints: [], deliveries: [] };
}

export async function dispatchTestWebhook(topic: string) {
  if (API_URL) {
    try {
      const res = await fetch(`${API_URL}/api/v2/webhooks/test`, {
        method: "POST",
        headers: { "Content-Type": "application/json" },
        body: JSON.stringify({ event_topic: topic }),
      });
      const json = await res.json();
      if (json.success && Array.isArray(json.data)) return json.data;
    } catch {}
  }
  return [{ delivery_id: `dlv_${Date.now()}`, event_topic: topic, signature: "sha256=demo9a8f7c6b", status: "delivered" }];
}

export async function fetchMetrics(): Promise<MetricsSnapshot> {
  if (API_URL) {
    try {
      const res = await fetch(`${API_URL}/api/v2/metrics`);
      const json = await res.json();
      if (json.success && json.data) return json.data;
    } catch {}
  }
  return { uptime_seconds: 120, total_requests: 42, total_errors: 0, avg_latency_ms: 0.9, p95_latency_ms: 1.8, ai_requests: 6, ai_prompt_tokens: 144, ai_completion_tokens: 228, prompt_injections_blocked: 1, workflow_runs: 3 };
}

export async function executeGraphQL(query: string): Promise<string> {
  if (API_URL) {
    try {
      const res = await fetch(`${API_URL}/graphql`, {
        method: "POST",
        headers: { "Content-Type": "application/json" },
        body: JSON.stringify({ query }),
      });
      const json = await res.json();
      return JSON.stringify(json, null, 2);
    } catch {}
  }
  return JSON.stringify({ data: { health: { status: "healthy", version: "2.0.0", runtime: "C++20" } }, extensions: { engine: "AetherCore GraphQL v2.0" } }, null, 2);
}
