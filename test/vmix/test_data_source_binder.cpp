#include "../../frontend/vmix/DataSourceBinder.hpp"

#include <cassert>
#include <iostream>
#include <string>
#include <vector>

using namespace obs::vmix;

namespace {

struct WriteRecord {
	std::string sourceUuid;
	std::string propertyKey;
	std::string value;
};

void TestCsvParsingAndValidation()
{
	DataSourceBinder binder([](std::string_view, std::string_view, std::string_view) { return true; });
	assert(!binder.LoadCsv(""));
	assert(!binder.LoadCsv("Name,Role\n\"Unclosed quote,Host"));

	const std::string csv = "Name,Role,Score\r\n"
				"\"Doe, \"\"Jane\"\"\",Host,12\r\n"
				"Alex,Guest\r\n";
	assert(binder.LoadCsv(csv));
	assert(binder.ColumnCount() == 3);
	assert(binder.RowCount() == 2);
	assert(binder.GetValue(0, "Name") == "Doe, \"Jane\"");
	assert(binder.GetValue(0, "Score") == "12");
	assert(binder.GetValue(1, "Score") == "");
	assert(!binder.GetValue(2, "Name").has_value());
	assert(!binder.GetValue(0, "Missing").has_value());

	// Failed reload preserves prior loaded table.
	assert(!binder.LoadCsv("\"bad"));
	assert(binder.RowCount() == 2);
}

void TestBindingsNavigationAndDiffSync()
{
	std::vector<WriteRecord> writes;
	DataSourceBinder binder([&writes](std::string_view src, std::string_view prop, std::string_view val) {
		writes.push_back(WriteRecord{std::string(src), std::string(prop), std::string(val)});
		return true;
	});

	assert(binder.LoadCsv("Name,Title\nAlice,Anchor\nBob,Anchor\n"));
	assert(!binder.BindField("", "lt-1", "text"));
	assert(binder.BindField("Name", "lt-1", "name_text"));
	assert(binder.BindField("Title", "lt-1", "title_text"));
	assert(binder.BindingCount() == 2);

	// First sync writes both fields.
	assert(binder.SyncChanged() == 2);
	assert(writes.size() == 2);
	assert(writes[0].value == "Alice");
	assert(writes[1].value == "Anchor");

	// Repeating SyncChanged with unchanged data writes nothing.
	assert(binder.SyncChanged() == 0);

	// Moving to row 1 only writes Name because Title stayed "Anchor".
	assert(binder.NextRow());
	assert(binder.SelectedRow() == 1);
	assert(!binder.NextRow(false));
	assert(binder.SyncChanged() == 1);
	assert(writes.back().propertyKey == "name_text");
	assert(writes.back().value == "Bob");

	// Wrap navigation works both ways.
	assert(binder.NextRow(true));
	assert(binder.SelectedRow() == 0);
	assert(binder.PreviousRow(true));
	assert(binder.SelectedRow() == 1);

	// ForceSync re-emits both fields.
	assert(binder.ForceSync() == 2);
	assert(binder.UnbindField("lt-1", "title_text"));
	assert(!binder.UnbindField("lt-1", "title_text"));
	assert(binder.BindingCount() == 1);
}

} // namespace

int main()
{
	TestCsvParsingAndValidation();
	TestBindingsNavigationAndDiffSync();
	std::cout << "test_data_source_binder: all 2 test suites passed\n";
	return 0;
}
