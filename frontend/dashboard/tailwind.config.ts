import type { Config } from "tailwindcss";

const config: Config = {
  content: [
    "./src/pages/**/*.{js,ts,jsx,tsx,mdx}",
    "./src/components/**/*.{js,ts,jsx,tsx,mdx}",
    "./src/app/**/*.{js,ts,jsx,tsx,mdx}",
  ],
  theme: {
    extend: {
      colors: {
        aether: {
          950: "#06080f",
          900: "#0b1020",
          800: "#121a31",
          700: "#1c2848",
          500: "#3b82f6",
          400: "#60a5fa",
          accent: "#22d3ee",
        },
      },
    },
  },
  plugins: [],
};

export default config;
