import type { Metadata } from "next";
import "./globals.css";

export const metadata: Metadata = {
  title: "AetherCore — AI-Native C++ Application Platform",
  description:
    "Unified developer console for AetherCore: high-performance C++20 runtime, AI Agents & RAG, automatic N+1 query prevention, multi-tenant security, and Render + Vercel orchestration.",
};

export default function RootLayout({
  children,
}: Readonly<{
  children: React.ReactNode;
}>) {
  return (
    <html lang="en" className="dark">
      <body className="min-h-screen bg-[#06080f] text-slate-100 antialiased">
        {children}
      </body>
    </html>
  );
}
