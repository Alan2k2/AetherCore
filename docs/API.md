# AetherCore REST API Reference (v1)

## Standard Response Envelope

### Success
```json
{
  "success": true,
  "data": {},
  "message": "Operation completed successfully",
  "meta": {
    "request_id": "req_1948a_1",
    "version": "v1"
  }
}
```

### Error
```json
{
  "success": false,
  "error": {
    "code": "VALIDATION_ERROR",
    "message": "Valid email and password (min 6 chars) are required."
  },
  "meta": {
    "request_id": "req_1948a_2",
    "version": "v1"
  }
}
```

## Endpoints

| Method | Path | Description |
|---|---|---|
| `GET` | `/health` | Render health probe (`{"status":"healthy","service":"aether-api","version":"0.1.0"}`) |
| `GET` | `/` | Platform metadata & endpoint directory |
| `POST` | `/api/v1/auth/register` | Register a new user and return a signed JWT |
| `POST` | `/api/v1/auth/login` | Authenticate user (demo: `admin@aethercore.dev` / `aether123`) |
| `GET` | `/api/v1/users` | List users in current organization |
| `GET` | `/api/v1/projects` | List tenant-scoped projects |
| `POST` | `/api/v1/projects` | Create a new project with API key prefix |
| `GET` | `/api/v1/agents` | List configured AI agents and allowed tools |
| `POST` | `/api/v1/knowledge-bases` | Upload text/markdown for RAG chunking & queue embedding job |
| `POST` | `/api/v1/chat` | Send prompt to AI Gateway (RAG + tool calling + prompt guard) |
| `GET` | `/api/v1/chat/history` | Retrieve tenant conversation history |
| `GET` | `/api/v1/files` | List stored file metadata |
| `POST` | `/api/v1/files` | Validate MIME/size and register object storage metadata |
| `GET` | `/api/v1/jobs` | List background worker jobs |
| `POST` | `/api/v1/jobs` | Enqueue an async background job (returns `202 Accepted` + `job_id`) |
| `GET` | `/api/v1/notifications` | List platform notifications |
| `GET` | `/api/v1/billing` | Retrieve organization plan & token/request usage |
| `GET` | `/api/v1/audit-logs` | Retrieve structured security & AI tool audit logs |
