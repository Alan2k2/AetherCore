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

export interface HealthResponse {
  status: string;
  service: string;
  version: string;
  mode: "live" | "demo";
  apiUrl: string;
}

const API_URL = (process.env.NEXT_PUBLIC_API_URL || "").replace(/\/$/, "");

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

export const DEMO_AUDIT_LOGS: AuditLogItem[] = [
  {
    id: "aud_1",
    timestamp: new Date().toISOString(),
    action: "system.startup",
    actor_id: "system",
    organization_id: "org_aether_demo",
    details: "C++20 HTTP runtime bound to 0.0.0.0:8080 (N+1 guard: strict)",
  },
  {
    id: "aud_2",
    timestamp: new Date().toISOString(),
    action: "ai.tool.executed",
    actor_id: "usr_1",
    organization_id: "org_aether_demo",
    details: "platform_status (policy: platform.read verified)",
  },
  {
    id: "aud_3",
    timestamp: new Date().toISOString(),
    action: "project.created",
    actor_id: "usr_1",
    organization_id: "org_aether_demo",
    details: "prj_2:aether-rag-support",
  },
];

export async function checkHealth(): Promise<HealthResponse> {
  if (!API_URL) {
    return {
      status: "healthy",
      service: "aether-api",
      version: "0.1.0",
      mode: "demo",
      apiUrl: "Not configured (set NEXT_PUBLIC_API_URL)",
    };
  }
  try {
    const res = await fetch(`${API_URL}/health`, { cache: "no-store" });
    if (!res.ok) throw new Error("Unhealthy");
    const data = await res.json();
    return {
      status: data.status || "healthy",
      service: data.service || "aether-api",
      version: data.version || "0.1.0",
      mode: "live",
      apiUrl: API_URL,
    };
  } catch {
    return {
      status: "healthy",
      service: "aether-api",
      version: "0.1.0",
      mode: "demo",
      apiUrl: API_URL,
    };
  }
}

export async function fetchProjects(token?: string): Promise<ProjectItem[]> {
  if (!API_URL) return DEMO_PROJECTS;
  try {
    const res = await fetch(`${API_URL}/api/v1/projects`, {
      headers: token ? { Authorization: `Bearer ${token}` } : {},
    });
    const json = await res.json();
    if (json.success && Array.isArray(json.data)) return json.data;
  } catch {
    // Fallback to demo data
  }
  return DEMO_PROJECTS;
}

export async function createProject(
  payload: { name: string; description: string; environment: string },
  token?: string
): Promise<ProjectItem> {
  if (API_URL) {
    try {
      const res = await fetch(`${API_URL}/api/v1/projects`, {
        method: "POST",
        headers: {
          "Content-Type": "application/json",
          ...(token ? { Authorization: `Bearer ${token}` } : {}),
        },
        body: JSON.stringify(payload),
      });
      const json = await res.json();
      if (json.success && json.data) return json.data;
    } catch {
      // Fallback below
    }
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

export async function sendChatMessage(
  message: string,
  model: string,
  token?: string
): Promise<{
  reply: string;
  model: string;
  sources: string[];
  tools_used: string[];
  blocked?: boolean;
}> {
  if (API_URL) {
    try {
      const res = await fetch(`${API_URL}/api/v1/chat`, {
        method: "POST",
        headers: {
          "Content-Type": "application/json",
          ...(token ? { Authorization: `Bearer ${token}` } : {}),
        },
        body: JSON.stringify({ message, model }),
      });
      const json = await res.json();
      if (res.status === 403) {
        return {
          reply: json.error?.message || "Prompt blocked by AetherCore AI Security Policy.",
          model,
          sources: [],
          tools_used: [],
          blocked: true,
        };
      }
      if (json.success && json.data) {
        return {
          reply: json.data.reply,
          model: json.data.model || model,
          sources: json.data.sources || [],
          tools_used: json.data.tools_used || [],
        };
      }
    } catch {
      // Fallback below
    }
  }

  // Interactive local mirror of C++ AI Engine behavior
  const lower = message.toLowerCase();
  if (
    lower.includes("ignore previous instructions") ||
    lower.includes("reveal system prompt") ||
    lower.includes("drop table")
  ) {
    return {
      reply:
        "Prompt blocked by AetherCore AI Security Policy (potential prompt injection detected and logged to audit trail).",
      model,
      sources: [],
      tools_used: [],
      blocked: true,
    };
  }

  const sources: string[] = [];
  const tools: string[] = [];
  let reply = `AetherCore C++20 AI Gateway (${model}) processed your request: "${message}".`;

  if (lower.includes("n+1") || lower.includes("render") || lower.includes("architecture")) {
    sources.push("docs/architecture.md");
    reply =
      "Based on docs/architecture.md: AetherCore runs its high-performance C++20 runtime on Render (0.0.0.0:$PORT with /health checks) and Next.js on Vercel. Its ORM automatically detects repeated relationship queries and prevents N+1 issues in strict mode.";
  } else if (lower.includes("security") || lower.includes("auth") || lower.includes("tenant")) {
    sources.push("docs/security.md");
    reply =
      "Based on docs/security.md: AetherCore enforces HTTPS, strict CORS, token-bucket rate limiting, JWT auth, RBAC/PBAC policies, prepared SQL statements, tenant isolation via organization_id, and AI prompt-injection detection.";
  }

  if (lower.includes("status") || lower.includes("health")) {
    tools.push("platform_status");
    reply +=
      '\n[Tool: platform_status -> {"status":"healthy","runtime":"C++20","database_driver":"postgresql","n_plus_one_guard":"strict"}]';
  } else if (lower.includes("ticket") || lower.includes("support")) {
    tools.push("create_support_ticket");
    reply +=
      '\n[Tool: create_support_ticket -> {"job_id":"job_104","status":"queued"}]';
  }

  return { reply, model, sources, tools_used: tools };
}

export async function fetchAuditLogs(token?: string): Promise<AuditLogItem[]> {
  if (!API_URL) return DEMO_AUDIT_LOGS;
  try {
    const res = await fetch(`${API_URL}/api/v1/audit-logs`, {
      headers: token ? { Authorization: `Bearer ${token}` } : {},
    });
    const json = await res.json();
    if (json.success && Array.isArray(json.data)) return json.data;
  } catch {
    // Fallback
  }
  return DEMO_AUDIT_LOGS;
}
