// "bash backend/web-config.sh" writes config.js (ignored by Git) from backend/.env.
// The publishable key is meant for browsers: on its own it can read nothing.
window.AGRINODE_CONFIG = {
  url: "",  // https://<project>.supabase.co
  key: "",  // sb_publishable_...
};
