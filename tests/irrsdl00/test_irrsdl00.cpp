#include "tests/irrsdl00/test_irrsdl00.hpp"

#include <arpa/inet.h>
#include <sys/stat.h>

#include <cstring>
#include <string>

#include "irrsdl00.hpp"
#include "sear.h"
#include "tests/mock/irrsdl64.hpp"
#include "tests/unit_test_utilities.hpp"
#include "tests/unity/unity.h"

namespace {
enum class SearchScenario {
  continuation,
  continuation_end,
  resize,
  restricted,
  empty,
  failure,
  invalid_result,
  no_progress
};
SearchScenario search_scenario;
int search_calls;
bool search_arguments_valid;

void mock_keyring_search(uint8_t *function_code, char *owner, char *ring,
                         void *parameter_list, uint32_t *saf_rc,
                         uint32_t *racf_rc, uint32_t *reason) {
  auto *parms = static_cast<cddlx_get_ring_t *>(parameter_list);
  ++search_calls;
  search_arguments_valid &= *function_code == 0x0D;
  if ((search_scenario == SearchScenario::continuation ||
      search_scenario == SearchScenario::continuation_end ||
       search_scenario == SearchScenario::no_progress) && search_calls == 2) {
    std::string returned_owner(owner + 1, static_cast<unsigned char>(owner[0]));
    std::string returned_ring(ring + 1, static_cast<unsigned char>(ring[0]));
    __e2a_l(returned_owner.data(), returned_owner.size());
    __e2a_l(returned_ring.data(), returned_ring.size());
    search_arguments_valid &= parms->cddlx_ring_srch_type == 1 &&
                              returned_owner == "USER1" &&
                              returned_ring == "Ring A";
  } else {
    search_arguments_valid &= parms->cddlx_ring_srch_type == 0 &&
                              owner[0] == 0 && ring[0] == 0;
  }

  *saf_rc = *racf_rc = *reason = 0;
  if (search_scenario == SearchScenario::resize && search_calls == 1) {
    *saf_rc = *racf_rc = 8;
    *reason = 40;
    parms->cddlx_ring_res_len = RING_INFO_BUFFER_SIZE * 2;
    return;
  }
  if (search_scenario == SearchScenario::resize && search_calls == 2) {
    search_arguments_valid &= parms->cddlx_ring_res_len ==
                              RING_INFO_BUFFER_SIZE * 2;
  }
  if (search_scenario == SearchScenario::continuation_end &&
      search_calls == 2) {
    *saf_rc = *racf_rc = 8;
    *reason = 32;
    return;
  }
  if (search_scenario == SearchScenario::empty ||
      search_scenario == SearchScenario::failure) {
    *saf_rc = *racf_rc = 8;
    *reason = search_scenario == SearchScenario::empty ? 32 : 8;
    return;
  }

  if ((search_scenario == SearchScenario::continuation && search_calls == 1) ||
      (search_scenario == SearchScenario::continuation_end &&
       search_calls == 1) ||
      search_scenario == SearchScenario::no_progress) {
    *saf_rc = *racf_rc = 4;
  } else if (search_scenario == SearchScenario::restricted) {
    *saf_rc = *racf_rc = 4;
    *reason = 8;
  }

  char *output = reinterpret_cast<char *>(parms->cddlx_ring_res_ptr);
  uint32_t count = htonl(1);
  std::memcpy(output, &count, sizeof(count));
  size_t offset = sizeof(count);
  if (search_scenario == SearchScenario::invalid_result) {
    output[offset] = 9;
    return;
  }
  auto write_field = [&](const std::string &value) {
    output[offset++] = static_cast<char>(value.size());
    std::memcpy(output + offset, value.data(), value.size());
    __a2e_l(output + offset, value.size());
    offset += value.size();
  };
  write_field(search_calls == 2 &&
                      search_scenario == SearchScenario::continuation
                  ? "USER2"
                  : "USER1");
  write_field(search_calls == 2 &&
                      search_scenario == SearchScenario::continuation
                  ? "Ring B"
                  : "Ring A");
  count = htonl(1);
  std::memcpy(output + offset, &count, sizeof(count));
  offset += sizeof(count);
  write_field("CERTAUTH");
  write_field("Certificate");
}

nlohmann::json run_keyring_search(SearchScenario scenario) {
  search_scenario = scenario;
  search_calls = 0;
  search_arguments_valid = true;
  irrsdl64_handler_mock = mock_keyring_search;
  const std::string input = R"({"operation":"search","admin_type":"keyring"})";
  sear_result_t *result = sear(input.c_str(), input.size(), false);
  irrsdl64_handler_mock = nullptr;
  return nlohmann::json::parse(result->result_json);
}
}  // namespace

void test_search_keyrings_continuation() {
  auto result = run_keyring_search(SearchScenario::continuation);
  TEST_ASSERT_TRUE(search_arguments_valid);
  TEST_ASSERT_EQUAL_INT(2, search_calls);
  TEST_ASSERT_EQUAL_INT(2, result["profiles"].size());
  TEST_ASSERT_EQUAL_STRING(
      "USER1", result["profiles"][0]["owner"].get<std::string>().c_str());
  TEST_ASSERT_EQUAL_STRING(
      "Ring A", result["profiles"][0]["keyring"].get<std::string>().c_str());
  TEST_ASSERT_EQUAL_STRING(
      "USER2", result["profiles"][1]["owner"].get<std::string>().c_str());
  TEST_ASSERT_EQUAL_STRING(
      "Ring B", result["profiles"][1]["keyring"].get<std::string>().c_str());
  TEST_ASSERT_EQUAL_INT(0,
                        result["return_codes"]["sear_return_code"].get<int>());
}

void test_search_keyrings_continuation_end() {
  auto result = run_keyring_search(SearchScenario::continuation_end);
  TEST_ASSERT_TRUE(search_arguments_valid);
  TEST_ASSERT_EQUAL_INT(2, search_calls);
  TEST_ASSERT_EQUAL_INT(1, result["profiles"].size());
  TEST_ASSERT_EQUAL_INT(0,
                        result["return_codes"]["sear_return_code"].get<int>());
}

void test_search_keyrings_resize() {
  auto result = run_keyring_search(SearchScenario::resize);
  TEST_ASSERT_TRUE(search_arguments_valid);
  TEST_ASSERT_EQUAL_INT(2, search_calls);
  TEST_ASSERT_EQUAL_INT(1, result["profiles"].size());
  TEST_ASSERT_EQUAL_INT(0,
                        result["return_codes"]["sear_return_code"].get<int>());
}

void test_search_keyrings_restricted() {
  auto result = run_keyring_search(SearchScenario::restricted);
  TEST_ASSERT_EQUAL_INT(1, result["profiles"].size());
  TEST_ASSERT_EQUAL_INT(8,
                        result["return_codes"]["racf_reason_code"].get<int>());
  TEST_ASSERT_EQUAL_INT(4,
                        result["return_codes"]["sear_return_code"].get<int>());
}

void test_search_keyrings_empty() {
  auto result = run_keyring_search(SearchScenario::empty);
  TEST_ASSERT_TRUE(result["profiles"].is_array());
  TEST_ASSERT_EQUAL_INT(0, result["profiles"].size());
  TEST_ASSERT_EQUAL_INT(0,
                        result["return_codes"]["sear_return_code"].get<int>());
}

void test_search_keyrings_failure() {
  auto result = run_keyring_search(SearchScenario::failure);
  TEST_ASSERT_TRUE(result.contains("errors"));
  TEST_ASSERT_EQUAL_INT(4,
                        result["return_codes"]["sear_return_code"].get<int>());
}

void test_search_keyrings_invalid_result() {
  auto result = run_keyring_search(SearchScenario::invalid_result);
  TEST_ASSERT_TRUE(result.contains("errors"));
  TEST_ASSERT_EQUAL_INT(4,
                        result["return_codes"]["sear_return_code"].get<int>());
}

void test_search_keyrings_no_progress() {
  auto result = run_keyring_search(SearchScenario::no_progress);
  TEST_ASSERT_TRUE(search_arguments_valid);
  TEST_ASSERT_EQUAL_INT(2, search_calls);
  TEST_ASSERT_TRUE(result.contains("errors"));
}

/*************************************************************************/
/* Keyring                                                               */
/*************************************************************************/
void test_generate_extract_keyring_request() {
  test_extract_request_irrsdl00_generation(TEST_EXTRACT_KEYRING_REQUEST_JSON,
                                           TEST_EXTRACT_KEYRING_REQUEST_RAW,
                                           false);
}

void test_parse_extract_keyring_result() {
  test_parse_extract_irrsdl00_result(TEST_EXTRACT_KEYRING_REQUEST_JSON,
                                     TEST_EXTRACT_KEYRING_RESULT_JSON,
                                     TEST_EXTRACT_KEYRING_RESULT_RAW, false);
}

void test_parse_extract_keyring_result_keyring_not_found() {
  test_parse_extract_irrsdl00_result_keyring_not_found(
      TEST_EXTRACT_KEYRING_REQUEST_KEYRING_NOT_FOUND_JSON,
      TEST_EXTRACT_KEYRING_RESULT_KEYRING_NOT_FOUND_JSON, false);
}

void test_parse_extract_keyring_result_required_parameter_missing() {
  test_validation_errors(
      TEST_EXTRACT_KEYRING_REQUEST_REQUIRED_PARAMETER_MISSING_JSON,
      TEST_PARAMETER_VALIDATION_ERROR_RESULT_JSON, false);
}

void test_generate_add_keyring_request() {
  test_add_request_irrsdl00_generation(TEST_ADD_KEYRING_REQUEST_JSON,
                                       TEST_ADD_KEYRING_REQUEST_RAW, false);
}

void test_generate_delete_keyring_request() {
  test_delete_request_irrsdl00_generation(
      TEST_DELETE_KEYRING_REQUEST_JSON, TEST_DELETE_KEYRING_REQUEST_RAW, false);
}
