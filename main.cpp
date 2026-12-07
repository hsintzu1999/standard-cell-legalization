#include <bits/stdc++.h>
using namespace std;

namespace fs = std::filesystem;

/* --------------------- 定義結構來存儲每個元件、行、網路等資訊 --------------------- */
struct Cell {
    // string name;
    // double width, height;
    // double x_gp, y_gp;  // Global placement coordinates
    // double x_legal, y_legal;  // Legalized placement coordinates
    // char orientation;
    // bool isFixed;
    // double weight;
    // int netCount;

    string name;
    int width, height;
    int x_gp, y_gp;  // Global placement coordinates
    int x_legal, y_legal;  // Legalized placement coordinates
    char orientation;
    bool isFixed;
    double weight;
    int netCount;
};

struct Pin {
    string cellName;
    string pinType;
    double xOffset, yOffset;
};

struct Net {
    int degree;
    string netName;
    vector<Pin> pins;  // (object_name, "I" or "O")
};

struct Row {
    // int orientation;  // 0 for horizontal, 1 for vertical
    // double coordinate;  // Y-coordinate of the row
    // double height;
    // double width;
    // double siteSpacing;
    // double subrowOrigin;  // X-coordinate start of the row
    // int numSites;  // Number of sites available in the row
    
    int orientation;  // 0 for horizontal, 1 for vertical
    int coordinate;  // Y-coordinate of the row
    int height;
    int width;
    int siteSpacing;
    int subrowOrigin;  // X-coordinate start of the row
    int numSites;  // 
};

// Clustering of rows for binary indexing
struct RowCluster {
    RowCluster *left = nullptr, *right = nullptr;
    Row *centralRow = nullptr;  // Middle row for this cluster
    double radius;  // Distance to farthest row in cluster
};

struct savedRow
{
    Row row;
    int rightX;
    vector<Cell> savedCells;
};

// 新增一個結構來存儲搜尋結果
struct PlacementResult {
    Row* row = nullptr;
    int x = 0;
    int cost = numeric_limits<int>::max();
    size_t rowIndex = 0;
    bool found = false;
};

vector<Cell> cells;
map<string, size_t> cellMap;
vector<Net> nets;
vector<Row> rows;
RowCluster* rootCluster;
double maxX;

/* --------------------- 讀檔函式 --------------------- */

// Function to read .nodes file
void readNodesFile(const string &filename) {
    ifstream infile(filename);
    string line;
    while (getline(infile, line)) {
        istringstream iss(line);
        string name;
        double width, height;
        string terminal;
        bool isFixed = false;
        if (iss >> name >> width >> height) {
            if (line.find("terminal") != string::npos) {
                isFixed = true;
            }
            int width_temp = ceil(width);
            int height_temp = ceil(height);
            cells.push_back({name, width_temp, height_temp, 0, 0, 0, 0, 'N', isFixed, 1.0}); // 默認權重為1.0
            // cells.push_back({name, width, height, 0, 0, 0, 0, 'N', isFixed, 1.0}); // 默認權重為1.0
            cellMap[name] = cells.size() - 1;
        }
    }
    infile.close();
}

// Function to read .nets file
void readNetsFile(const string &filename) {
    ifstream infile(filename);
    string line;
    int netOrder = 0;

    while (getline(infile, line)) {
        if (line.find("NetDegree") != string::npos) {
            Net net;
            istringstream iss(line);
            int degree;
            string placeholder;
            iss >> placeholder >> placeholder >> degree;
            net.degree = degree;
            net.netName = to_string(netOrder++);

            for (int i = 0; i < degree; ++i) {
                getline(infile, line);
                istringstream issPin(line);
                string cellName, pinType;
                double xOffset, yOffset;
                issPin >> cellName >> pinType >> placeholder >> xOffset >> yOffset;

                if (cellMap.find(cellName) == cellMap.end()) {
                    cout << "Cell " << cellName << " not found in nodes file" << endl;
                }
                else {
                    cells[cellMap[cellName]].netCount++;
                }
                net.pins.push_back({cellName, pinType, xOffset, yOffset});
            }
            nets.push_back(net);
        }
    }
    infile.close();
}

// Function to read .pl file
void readPlFile(const string &filename) {
    ifstream infile(filename);
    string line;

    while (getline(infile, line)) {
        istringstream iss(line);
        string name;
        double x, y;
        char orientation;
        string ph;
        if (iss >> name >> x >> y >> ph >> orientation) {
            auto &cell = cells[cellMap[name]];
            // cell.x_gp = x;
            // cell.y_gp = y;
            cell.x_gp = ceil(x);
            cell.y_gp = ceil(y);
            cell.orientation = orientation;
            if (line.find("FIXED") != string::npos) {
                cell.isFixed = true;
            }
        }
    }
    infile.close();
}

// Function to read .scl file
void readSclFile(const string &filename) {
    ifstream infile(filename);
    string line;

    while (getline(infile, line)) {
        if (line.find("CoreRow") != string::npos) {
            Row row;

            if (line.find("Horizontal") != string::npos) {
                row.orientation = 0;
            }
            else if (line.find("Vertical") != string::npos) {
                row.orientation = 1;
            }
            else{
                row.orientation = -1;  // Invalid orientation
            }

            string placeholder;

            getline(infile, line); // Coordinate
            istringstream iss1(line);
            iss1 >> placeholder >> placeholder >> row.coordinate;

            getline(infile, line); // Height
            istringstream iss2(line);
            iss2 >> placeholder >> placeholder >> row.height;

            getline(infile, line); // Width
            istringstream iss3(line);
            iss3 >> placeholder >> placeholder >> row.width;

            getline(infile, line); // SiteSpacing
            istringstream iss4(line);
            iss4 >> placeholder >> placeholder >> row.siteSpacing;

            getline(infile, line); // SiteOrient
            getline(infile, line); // SiteSymmetry

            getline(infile, line); // SubrowOrigin and NumSites
            istringstream iss5(line);
            iss5 >> placeholder >> placeholder >> row.subrowOrigin >> placeholder >> placeholder >> row.numSites;

            maxX = row.subrowOrigin + (row.numSites - 1) * row.siteSpacing;
            // cout << "Row " << rows.size() << ": " << row.coordinate << " " << row.height << " " << row.width << " " << row.subrowOrigin << " " << row.numSites << std::endl;
            rows.push_back(row);
        }
    }
    infile.close();
}

// Function to read .wts file
void readWeightsFile(const string &filename) {
    ifstream infile(filename);
    string line;

    while (getline(infile, line)) {
        istringstream iss(line);
        string name;
        double weight;
        if (iss >> name >> weight) {
            for (auto &cell : cells) {
                if (cell.name == name) {
                    cell.weight = weight;
                }
            }
        }
    }
    infile.close();
}

// Function to read .aux file
void readAuxFile(const string &foldername) {
    string filename = foldername.substr(foldername.find_last_of("/") + 1, foldername.length() - 1) + ".aux";
    ifstream infile(foldername + '/' + filename);
    string line;
    if (getline(infile, line)) {
        istringstream iss(line);
        string placeholder, placeholder2, nodesFile, netsFile, wtsFile, plFile, sclFile;
        if (iss >> placeholder >> placeholder2 >> nodesFile >> netsFile >> wtsFile >> plFile >> sclFile) {
            // 依次讀取其他文件
            readNodesFile(foldername + '/' + nodesFile);
            readNetsFile(foldername + '/' + netsFile);
            readWeightsFile(foldername + '/' + wtsFile);
            readPlFile(foldername + '/' + plFile);
            readSclFile(foldername + '/' + sclFile);
        }
    }
    infile.close();
}

/* --------------------- 合法化佈局函式 --------------------- */

int manhattanDistance(int x1, int y1, int x2, int y2) {
    return abs(x1 - x2) + abs(y1 - y2);
}

int calculateHPWL(const Cell& cell, int newX, int newY) {
    return manhattanDistance(cell.x_gp, cell.y_gp, newX, newY);
}

PlacementResult findGapInRow(const Cell& cell, savedRow& legalizedRow, size_t rowIndex, PlacementResult &result) {
    // PlacementResult result;
    auto& row_cells = legalizedRow.savedCells;
    
    // sort the cells
    sort(row_cells.begin(), row_cells.end(), 
         [](const Cell& a, const Cell& b) { return a.x_legal < b.x_legal; });

    int rowEnd = legalizedRow.row.subrowOrigin + 
                 legalizedRow.row.width * legalizedRow.row.numSites;
    // int cost = 0;

    // if row is empty
    if (row_cells.empty()) {
        if (cell.width <= legalizedRow.row.width * legalizedRow.row.numSites) {
            int cost = calculateHPWL(cell, result.x, legalizedRow.row.coordinate);
            if(cost < result.cost){
                result.x = legalizedRow.row.subrowOrigin;
                result.cost = cost;
                result.row = &legalizedRow.row;
                result.rowIndex = rowIndex;
                result.found = true;
            }
            return result;
        }
        return result;
    }

    // check the front
    int gapWidth = row_cells.front().x_legal - legalizedRow.row.subrowOrigin;
    if (gapWidth >= cell.width) {
        int alignedX = legalizedRow.row.subrowOrigin;
        if (alignedX + cell.width <= row_cells.front().x_legal) {
            int cost = calculateHPWL(cell, alignedX, legalizedRow.row.coordinate);
            if (cost < result.cost) {
                result.cost = cost;
                result.x = alignedX;
                result.row = &legalizedRow.row;
                result.rowIndex = rowIndex;
                result.found = true;
            }
            return result;
        }
    }

    // check the middle
    for (size_t j = 1; j < row_cells.size(); ++j) {
        int gapStart = row_cells[j - 1].x_legal + row_cells[j - 1].width;
        int gapEnd = row_cells[j].x_legal;
        gapWidth = gapEnd - gapStart;

        if (gapWidth >= cell.width) {
            int alignedX = gapStart;
            if (alignedX + cell.width <= gapEnd) {
                int cost = calculateHPWL(cell, alignedX, legalizedRow.row.coordinate);
                if (cost < result.cost) {
                    result.cost = cost;
                    result.x = alignedX;
                    result.row = &legalizedRow.row;
                    result.rowIndex = rowIndex;
                    result.found = true;
                }
            }
        }
    }

    // check the end
    int lastCellEnd = row_cells.back().x_legal + row_cells.back().width;
    gapWidth = rowEnd - lastCellEnd;
    
    if (gapWidth >= cell.width) {
        int alignedX = lastCellEnd;
        if (alignedX + cell.width <= rowEnd) {
            int cost = calculateHPWL(cell, alignedX, legalizedRow.row.coordinate);
            if (cost < result.cost) {
                result.cost = cost;
                result.x = alignedX;
                result.row = &legalizedRow.row;
                result.rowIndex = rowIndex;
                result.found = true;
            }
        }
    }

    return result;
}

// select row
pair<Row*, int> selectBestRow(const Cell& cell, vector<savedRow>& legalizedRows) {
    PlacementResult bestResult;

    // 首先嘗試直接放置
    for (size_t i = 0; i < rows.size(); ++i) {
        auto& lrow = legalizedRows[i];
        int rowEnd = lrow.row.subrowOrigin + lrow.row.width * lrow.row.numSites;
        
        if (lrow.rightX + cell.width <= rowEnd) {
            int idealX = max(cell.x_gp, lrow.rightX);
            if (idealX + cell.width <= rowEnd) {
                int cost = calculateHPWL(cell, idealX, lrow.row.coordinate);
                if (cost < bestResult.cost) {
                    bestResult.cost = cost;
                    bestResult.row = &lrow.row;
                    bestResult.x = idealX;
                    bestResult.rowIndex = i;
                    bestResult.found = true;
                }
            }
        }
    }

    // // 如果直接放置失敗，嘗試尋找空隙
    // if (!bestResult.found) {
    //     for (size_t i = 0; i < legalizedRows.size(); ++i) {
    //         auto gapResult = findGapInRow(cell, legalizedRows[i], i);
    //         if (gapResult.found && gapResult.cost < bestResult.cost) {
    //             bestResult = gapResult;
    //         }
    //     }
    // }
    for (size_t i = 0; i < legalizedRows.size(); ++i) {
        findGapInRow(cell, legalizedRows[i], i, bestResult);
        // if (gapResult.found && gapResult.cost < bestResult.cost) {
        //     bestResult = gapResult;
        // }
    }

    // update result
    if (bestResult.found) {
        Cell newCell = cell;
        newCell.x_legal = bestResult.x;
        newCell.y_legal = bestResult.row->coordinate;
        
        legalizedRows[bestResult.rowIndex].savedCells.push_back(newCell);
        legalizedRows[bestResult.rowIndex].rightX = 
            max(legalizedRows[bestResult.rowIndex].rightX, 
                bestResult.x + cell.width);
                
        return {bestResult.row, bestResult.x};
    }
    else{
        cout << "找不到位置" << endl;
        return {nullptr, 0};
    }

}

void legalizePlacement()
{
    // 
    sort(cells.begin(), cells.end(), [](const Cell &a, const Cell &b)
         { return a.x_gp < b.x_gp; });

    vector<savedRow> legalizedRows(rows.size());
    for (size_t i = 0; i < rows.size(); ++i)
    {
        legalizedRows[i].rightX = rows[i].subrowOrigin;
        legalizedRows[i].row = rows[i];
    }

    //
    for (auto &cell : cells) {
        if (cell.isFixed) {
            cell.x_legal = cell.x_gp;
            cell.y_legal = cell.y_gp;
            continue;
        }

        // 尋找最佳行位置
        pair<Row *, int> result = selectBestRow(cell, legalizedRows);
        if (result.first == nullptr) continue;
        // 更新cell位置
        cell.x_legal = result.second;
        cell.y_legal = result.first->coordinate;
    }
}

// 計算並輸出總位移與最大位移
void calculateDisplacement() {
    double totalDisplacement = 0.0;
    double maxDisplacement = 0.0;

    for (const auto& cell : cells) {
        double displacement = manhattanDistance(cell.x_gp, cell.y_gp, cell.x_legal, cell.y_legal);
        totalDisplacement += displacement;
        maxDisplacement = max(maxDisplacement, displacement);
    }

    cout << "Total displacement: " << totalDisplacement << endl;
    cout << "Maximum displacement: " << maxDisplacement << endl;
}

/* --------------------- 輸出結果 ---------------------*/

void writeAuxFile(const string &filename, const string &baseName) {
    ofstream outfile(filename);
    outfile << "RowBasedPlacement : " << baseName << ".nodes " 
            << baseName << ".nets " 
            << baseName << ".wts " 
            << baseName << ".pl " 
            << baseName << ".scl" << endl;
    outfile.close();
}

void writeNodesFile(const string &filename) {
    ofstream outfile(filename);
    outfile << "UCLA nodes 1.0\n" << endl;
    outfile << "NumNodes :  " << cells.size() << endl;
    int numTerminals = count_if(cells.begin(), cells.end(), [](const Cell& cell) { return cell.isFixed; });
    outfile << "NumTerminals :  " << numTerminals << "\n" << endl;

    setprecision(1);
    for (const auto &cell : cells) {
        outfile << "    " 
                << left << setw(8) << cell.name 
                << fixed << setprecision(1) 
                << left << setw(8) << cell.width 
                << left << setw(8) << cell.height;
        if (cell.isFixed) {
            outfile << " terminal";
        }
        outfile << endl;
    }
    outfile.close();
}


void writePlFile(const string &filename) {
    ofstream outfile(filename);
    outfile << "UCLA pl 1.0\n" << endl;

    for (const auto &cell : cells) {
        outfile << left << setw(8) << cell.name
                << fixed << setprecision(1) 
                << left << setw(9) << cell.x_legal 
                << left << setw(9) << cell.y_legal 
                << " : " << cell.orientation;
        if (cell.isFixed) {
            outfile << " /FIXED";
        }
        outfile << endl;
    }
    outfile.close();
}

void copyFile(const string &src, const string &dest) {
    try {
        fs::copy_file(src, dest, fs::copy_options::overwrite_existing);
        cout << "File copied from " << src << " to " << dest << endl;
    } catch (const fs::filesystem_error &e) {
        cerr << "Error copying file: " << e.what() << endl;
    }
}

/* --------------------- --------------------- */

int main(int argc, char* argv[]) {
    if (argc != 3) {
        cerr << "Usage: " << argv[0] << " <path_to_input_file> <output_name>" << endl;
        return 1;
    }

    string folderName = argv[1];
    string baseName = folderName.substr(folderName.find_last_of("/") + 1, folderName.length());
    string outName = argv[2];
    readAuxFile(folderName);
    
    // 合法化佈局
    legalizePlacement();
    calculateDisplacement();

    // 輸出結果（可以寫到 .pl 文件或其他地方
    sort(cells.begin(), cells.end(), [](const Cell &a, const Cell &b) {
        return a.name < b.name;
        });
    writeAuxFile(outName + ".aux", outName);  // update .aux
    // writeNodesFile(outName + ".nodes");  // update .nodes
    writePlFile(outName + ".pl");  // update .pl
    // check();

    // 直接複製不會改變的文件
    copyFile(folderName + '/' + baseName + ".nodes", outName + ".nodes");
    copyFile(folderName + '/' + baseName + ".nets", outName + ".nets");
    copyFile(folderName + '/' + baseName + ".wts", outName + ".wts");
    copyFile(folderName + '/' + baseName + ".scl", outName + ".scl");
    
    return 0;
}