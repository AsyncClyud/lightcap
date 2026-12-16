extern "C" int lightcap_host_icd_dep_fixture();

// Calls into the dependency so --as-needed keeps it in DT_NEEDED.
extern "C" int lightcap_host_icd_fixture() {
  return lightcap_host_icd_dep_fixture();
}
