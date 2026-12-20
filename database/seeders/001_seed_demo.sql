-- ============================================================================
-- AetherCore Demo Seeder
-- ============================================================================

INSERT INTO organizations (id, name, slug, plan)
VALUES ('org_aether_demo', 'AetherCore Labs', 'aethercore-labs', 'pro')
ON CONFLICT (id) DO NOTHING;

INSERT INTO projects (id, organization_id, name, description, environment, runtime)
VALUES
    ('prj_1', 'org_aether_demo', 'aether-core-api', 'Primary C++20 API Gateway & Multi-Tenant Runtime', 'production', 'cpp20-aether'),
    ('prj_2', 'org_aether_demo', 'aether-rag-support', 'Customer Support AI Agent with Vector RAG & Tool Policy', 'production', 'cpp20-ai-engine')
ON CONFLICT (id) DO NOTHING;
