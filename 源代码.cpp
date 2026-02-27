#include <graphics.h>
#include <iomanip>
#include <vector>
#include <ctime>
#include <cmath>
#include <conio.h>
#include <Windows.h>
#include <sstream>
#include <string>
#include <iostream>
#include <random>
#include <functional>
#include <fstream>

using namespace std;
double scale;
int laneCount;
int cnt_car = 0;//实时统计车辆数目
double crash_rate = 0;//事故率
int cnt_crash = 0;//实时记录撞车数量
int cnt_smallcar = 0;
int cnt_bigcar = 0;
double pressure = 0;
double pressure_sum = 0;
double average_pressure;
double friction = 0;
double friction_sum = 0;//每个叠加
double average_friction = 0;
class RandomGenerator {
private:
    mt19937 gen;
    function<double()> generator;
public:
    template<typename Distribution>
    RandomGenerator(Distribution& dist) {
        random_device rd;
        gen.seed(rd());
        generator = [&]() { return dist(gen); };
    }
    double generate() {
        return generator();
    }
    double operator()() {
        return generate();
    }
};

//定义车辆的类
struct Vehicle {
    int lane;
    double carlength, carwidth;
    double x, y, speed;
    int changeposition;
    bool haschanged;
    COLORREF color;
    double acceleration = 0;//11.14由李家宝加入，代表加速加速度。单位为50m/s^2
    double deacceleration = 0;//11.14由李家宝加入，代表减速加速度
    bool isAccelerating = 0;
    bool isChangingLane = 0;//记录是否处在变道状态
    bool isbreak = 0;
    double breaktime = 0;
    double breakperiod = 0;
    int targetLane;
    double changeProgress;
    double changeSpeed;
    double speed0;//李家宝添加，用于记录初始速度（跟随停止后）
    int change_cd = 100;//加入了换行cd
    double car_mass = 0;//加入了车辆质量，以吨为单位
    void draw() const {
        setfillcolor(color);          // 设置填充颜色
        setlinecolor(color);          // 让边框也是同色
        fillrectangle(int(x - carlength / 2), int(y - carwidth / 2), int(x + carlength / 2), int(y + carwidth / 2));
    }
};

struct Bridge {
    double bridgeLength, bridgeWidth, widthScale;
    // 采用此函数计算适合屏幕的窗口尺寸和缩放比例，准备绘制桥梁、车道
    // 根据屏幕分辨率调整窗口大小
    void calculateWindowSize(int& windowWidth, int& windowHeight, double& scale)const {
        int margin = 100;      //边缘留白
        //获取屏幕分辨率
        int maxscreenWidth = GetSystemMetrics(SM_CXSCREEN) - margin;
        int maxscreenHeight = GetSystemMetrics(SM_CYSCREEN) - margin;
        windowWidth = (int)bridgeLength;
        windowHeight = (int)(bridgeWidth * widthScale);
        // 确保窗口不超过屏幕分辨率
        double scaleX = static_cast<double>(maxscreenWidth) / windowWidth;
        double scaleY = static_cast<double>(maxscreenHeight) / windowHeight;
        double finalScaleFactor = min(scaleX, scaleY);

        scale = finalScaleFactor; //一个double类型的系数，根据输入长度和屏幕分辨率计算得到
        windowWidth = int(windowWidth * finalScaleFactor);
        windowHeight = int(windowHeight * finalScaleFactor);
        cout << scale << endl;  //李家宝添加，在终端输出相应机型对应的scale
        cout << windowWidth << " " << windowHeight << endl;//此行代码辅助调试，输出整个屏幕的x，y值。
        initgraph(windowWidth, windowHeight + 70);
    }
};

void drawDashedLine(int x1, int y1, int x2, int y2) {
    int dashLength = 10; // 虚线段长度
    int gapLength = 10; // 空白段长度
    int dx = x2 - x1;
    int dy = y2 - y1;
    int steps = max(abs(dx), abs(dy));
    float xIncrement = (float)dx / steps;
    float yIncrement = (float)dy / steps;

    for (int i = 0; i < steps; i += dashLength + gapLength) {
        int startX = (int)round(x1 + i * xIncrement);
        int startY = (int)round(y1 + i * yIncrement);
        int endX = (int)round(startX + dashLength * xIncrement);
        int endY = (int)round(startY + dashLength * yIncrement);

        if (endX > x2 || endY > y2) break; // 防止超出终点

        line(startX, startY, endX, endY); // 绘制虚线段
    }
}
bool observe(double d, vector<Vehicle> v, int aim_line, int j)//j为下标
{
    bool flag = 1;
    for (int i = 0; i <= v.size() - 1; i++)
    {
        if (v[i].lane == aim_line && abs(v[i].x - v[j].x) < v[i].carlength / 2 + v[j].carlength / 2 + 15 * scale)//不能太近初筛选
        {
            flag = 0;
            break;
        }
        if (aim_line <= laneCount / 2 - 1)//此时x坐标越小，位置越前。
        {
            if (v[i].lane == aim_line)
            {
                if (v[i].x < v[j].x)//该车在原车前面
                {
                    if (abs(v[i].x - v[j].x) < v[i].carlength / 2 + v[j].carlength / 2 + d && v[i].speed < v[j].speed0)
                    {
                        flag = 0;
                        break;
                    }
                }
                if (v[i].x > v[j].x)//该车在原车后面（追尾风险）
                {
                    if (v[i].speed > v[j].speed0 && abs(v[i].x - v[j].x) < v[i].carlength / 2 + v[j].carlength / 2 + d)
                    {
                        flag = 0;
                        break;
                    }
                }
            }
        }
        else if (aim_line >= laneCount / 2)//此时x坐标越大，位置越前
        {
            if (v[i].lane == aim_line)
            {
                if (v[i].x > v[j].x)//该车在原车前面
                {
                    if (abs(v[i].x - v[j].x) < v[i].carlength / 2 + v[j].carlength / 2 + d && v[i].speed < v[j].speed0)
                    {
                        flag = 0;
                        break;
                    }
                }
                if (v[i].x < v[j].x)//该车在原车后面（追尾风险）
                {
                    if (v[i].speed > v[j].speed0 && abs(v[i].x - v[j].x) < v[i].carlength / 2 + v[j].carlength / 2 + d)
                    {
                        flag = 0;
                        break;
                    }
                }
            }
        }

    }
    return flag;
}



int main() {
    Bridge bridge;
    cout << "请输入桥长（m）: ";
    cin >> bridge.bridgeLength;
    cout << "请输入桥宽放大率: ";
    cin >> bridge.widthScale;
    while (1) {
        cout << "请输入车道数：";
        cin >> laneCount;
        if (laneCount % 2 || laneCount < 1)cout << "输入错误！\n";
        else break;
    }
    bridge.bridgeWidth = 3.75 * laneCount;
    //调用桥梁绘制函数计算窗口大小
    int windowWidth, windowHeight;
    bridge.calculateWindowSize(windowWidth, windowHeight, scale);

    vector<Vehicle> vehicles;
    srand(unsigned int(time(0)));
    double time = 0;

    normal_distribution<> normalwidth(2.5, 0.1);
    normal_distribution<> normallength(5.5, 0.4);


    while (!_kbhit()) {
        cleardevice();
        pressure = 0;
        for (int i = 0; i <= int(vehicles.size()) - 1; i++)
        {
            pressure += vehicles[i].car_mass;
        }
        if (cnt_smallcar + cnt_bigcar != 0)
        {
            crash_rate = (100.0 * cnt_crash) / (cnt_smallcar + cnt_bigcar);
        }

        setlinecolor(WHITE);        // 设置线条为白色
        settextcolor(WHITE);        // 设置文字为白色
        int laneHeight = (int)(windowHeight / laneCount);//车道像素宽度
        for (int i = -1; i < laneCount; ++i) {
            drawDashedLine(0, (i + 1) * laneHeight + 1, windowWidth, (i + 1) * laneHeight + 1);
        }
        //绘制箭头
        for (int i = 0; i <= laneCount - 1; ++i) {
            settextstyle((int)(laneHeight / 2), 0, L"Arial");
            outtextxy(5, 1 + laneHeight * i + (int)(0.5 * laneHeight) - (int)(laneHeight / 4), i < laneCount / 2 ? L"←" : L"→");
        }

        // 生成新车
        if (rand() % (60 / laneCount) == 0) {
            int lane = rand() % laneCount;   //如果有车，车辆的随机位置

            //随机的车辆长与宽          
            double carwidth = (double)(RandomGenerator{ normalwidth }() * scale * bridge.widthScale);
            double carlength = (double)(RandomGenerator{ normallength }() * scale);
            int changeposition = 0;
            int flag_gen = 1;//判断能不能生成（生成两车不能距离过近）
            for (int i = 0; i <= int(vehicles.size()) - 1; i++)
            {
                if (vehicles[i].lane == lane)
                {
                    if (lane >= laneCount / 2 && vehicles[i].x < 20 * scale)//从右往左  20m为生成阈值
                    {
                        flag_gen = 0;
                        break;
                    }
                    else if (lane <= laneCount / 2 - 1 && windowWidth - vehicles[i].x < 20 * scale)
                    {
                        flag_gen = 0;
                        break;
                    }
                }
            }
            if (flag_gen == 1)
            {
                cnt_car++;
                cnt_smallcar++;
                vehicles.push_back(Vehicle{ lane,carlength * 0.6,carwidth * 0.6,
                    lane < laneCount / 2 ? double(windowWidth) : 0.0, //x坐标
                    double(laneHeight * lane + (int)(0.5 * laneHeight)) + 1,//y坐标
                    (double)((rand() % 3 + 17) * scale / 25), //这里速度数值为v（单位为m/s）除以50       
                    changeposition,
                    false,
                    RGB(rand() % 256, rand() % 256, rand() % 256),//随机速度
                    0.02 * scale,//加速度 1m/s^2
                    0.06 * scale,//减速度 3m/s^2
                    });
                vehicles[vehicles.size() - 1].changeSpeed = 3;
                vehicles[vehicles.size() - 1].car_mass = 1.5 * (vehicles[vehicles.size() - 1].carlength * vehicles[vehicles.size() - 1].carwidth) / ((bridge.bridgeWidth / 11.5) * scale * bridge.widthScale * 0.7 * 5.5 * scale * 0.8);//面积比例
            }
            vehicles[vehicles.size() - 1].speed0 = vehicles[vehicles.size() - 1].speed; //存储初速度（用于后续回复原速）

        }
        if (rand() % (480 / laneCount) == 0) {//1/80的概率生成一辆卡车
            int lane = rand() % laneCount;   //如果有车，车辆的随机位置
            //随机的车辆长与宽          
            double carwidth = (double)(RandomGenerator{ normalwidth }() * scale * bridge.widthScale);
            double carlength = (double)(RandomGenerator{ normallength }() * scale);

            normal_distribution<> normaltime(windowWidth / 2, 0.1);  //随机了变道位置概率分布
            int changeposition = (int)RandomGenerator{ normaltime }();  //随机了变道位置
            int flag_gen = 1;//判断能不能生成（生成两车不能距离过近）
            for (int i = 0; i <= int(vehicles.size()) - 1; i++)
            {
                if (vehicles[i].lane == lane)
                {
                    if (lane >= laneCount / 2 && vehicles[i].x < 25 * scale)//从右往左  25m为生成阈值
                    {
                        flag_gen = 0;
                        break;
                    }
                    else if (lane <= laneCount / 2 - 1 && windowWidth - vehicles[i].x < 25 * scale)
                    {
                        flag_gen = 0;
                        break;
                    }
                }
            }
            if (flag_gen == 1)
            {
                cnt_car++;
                cnt_bigcar++;
                vehicles.push_back(Vehicle{ lane,carlength * 1.8 ,carwidth * 1,//大约11m长,3m宽
                    lane < laneCount / 2 ? double(windowWidth) : 0.0, //x坐标
                    double(laneHeight * lane + (int)(0.5 * laneHeight)) + 1,//y坐标
                    (double)((rand() % 3 + 10) * scale / 25), //这是速度
                    changeposition,//没用，但是别删，免得出bug
                    false,
                    RGB(rand() % 256, rand() % 256, rand() % 256),//随机速度
                    0.01 * scale,//加速度 0.5m/s^2
                    0.03 * scale,//减速度 1.5m/s^2
                    });
                vehicles[vehicles.size() - 1].changeSpeed = 2;
            }
            vehicles[vehicles.size() - 1].speed0 = vehicles[vehicles.size() - 1].speed; //存储初速度（用于后续回复原速）
            vehicles[vehicles.size() - 1].car_mass = 12 * (vehicles[vehicles.size() - 1].carlength * vehicles[vehicles.size() - 1].carwidth) / ((bridge.bridgeWidth / 11.5) * scale * bridge.widthScale * 1.3 * 5.5 * scale * 1.8);//面积比例
        }
        // 更新车辆的位置
        int middleY = windowHeight / 2;  //桥面中心的位置
        //--------------------核心施工区域-------------------------//
        for (int i = 0; i <= int(vehicles.size()) - 1; i++) {   //将auto变成下标遍历，方便索引
            Vehicle v = vehicles[i]; //提高了代码兼容性，确保大家用v.写的代码能够插入          
            v.x += (v.y < middleY) ? -v.speed : v.speed;//直线行驶，上行、下行分开(这里嘉乐进行了改动，修改为靠右行驶)           
            //司机开始抬头观察（顺便看看装没装车）       
            bool turn_will = 1;//是否想变道？默认为是
            double front_distance = 8000;//前面那辆车的距离
            double front_speed = 10000;//前面那辆车的速度

            for (int j = 0; j <= int(vehicles.size()) - 1; j++)
            {
                if (i != j && (abs(vehicles[j].y - v.y) - v.carwidth / 2 - vehicles[j].carwidth / 2 < 0) && (abs(vehicles[j].x - v.x) - v.carlength / 2 - vehicles[j].carlength / 2 < 0) && !v.isbreak)//判断是否相撞！！！！！！！！！！！！！
                {
                    v.isbreak = 1;
                    v.breaktime = time;
                    cnt_crash++;
                    break;
                }
                if (i != j && vehicles[j].lane == v.lane)
                {
                    if (((v.x > vehicles[j].x && v.lane <= laneCount / 2 - 1) || (vehicles[j].x > v.x && v.lane >= laneCount / 2)) && abs(vehicles[j].x - v.x) - v.carlength / 2 - vehicles[j].carlength / 2 < front_distance) //车在本车前方&&距离< d
                    {
                        front_distance = abs(abs(vehicles[j].x - v.x) - v.carlength / 2 - vehicles[j].carlength / 2);
                        front_speed = vehicles[j].speed;
                    }
                }
            }
            if (v.isbreak)
            {
                v.speed = 0;
                v.breakperiod = time - v.breaktime;
                vehicles[i] = v;//更新
            }
            if (front_speed > v.speed0) { turn_will = 0; }//前车速度快，不变道
            if (front_distance >= 20 * scale) { turn_will = 0; }//前车远，不变道     
            //司机准备做决策,开始观察两侧
            //变道的逻辑(采用了肖同学的变道设计)
            int flag0 = 0;//当正式确认变道时，flag0将调整为1
            if (!v.isChangingLane && turn_will && !v.isbreak) {
                if (1) {
                    int targetLane = v.lane;
                    if (v.lane <= (laneCount / 2) - 1)//车处在半场下方
                    {
                        for (int k = 0; k <= (laneCount / 2) - 1; k++)
                        {
                            if (v.lane == k)
                            {
                                if (rand() % 2 == 0) //一半的概率，先检查下方，再检查上方
                                {
                                    if (k - 1 >= 0)
                                    {
                                        if (observe(front_distance, vehicles, k - 1, i))
                                        {
                                            targetLane = k - 1;
                                            flag0 = 1;
                                        }
                                    }
                                    if (k + 1 <= (laneCount / 2) - 1)
                                    {
                                        if (observe(front_distance, vehicles, k + 1, i))
                                        {
                                            targetLane = k + 1;
                                            flag0 = 1;
                                        }
                                    }
                                }
                                else//一半的概率，先检查上方，再检查下方
                                {
                                    if (k + 1 <= (laneCount / 2) - 1)
                                    {
                                        if (observe(front_distance, vehicles, k + 1, i))
                                        {
                                            targetLane = k + 1;
                                            flag0 = 1;
                                        }
                                    }
                                    if (k - 1 >= 0)
                                    {
                                        if (observe(front_distance, vehicles, k - 1, i))
                                        {
                                            targetLane = k - 1;
                                            flag0 = 1;
                                        }
                                    }
                                }
                            }
                        }
                    }
                    else//车在半场上方
                    {
                        for (int k = (laneCount / 2); k <= laneCount - 1; k++)
                        {
                            if (v.lane == k)
                            {
                                if (rand() % 2 == 0) //一半的概率，先检查下方，再检查上方
                                {
                                    if (k - 1 >= (laneCount / 2))
                                    {
                                        if (observe(front_distance, vehicles, k - 1, i))
                                        {
                                            targetLane = k - 1;
                                            flag0 = 1;
                                        }
                                    }
                                    if (k + 1 <= laneCount - 1)
                                    {
                                        if (observe(front_distance, vehicles, k + 1, i))
                                        {
                                            targetLane = k + 1;
                                            flag0 = 1;
                                        }
                                    }
                                }
                                else//一半的概率，先检查上方，再检查下方
                                {
                                    if (k + 1 <= laneCount - 1)
                                    {
                                        if (observe(front_distance, vehicles, k + 1, i))
                                        {
                                            targetLane = k + 1;
                                            flag0 = 1;
                                        }
                                    }
                                    if (k - 1 >= (laneCount / 2))
                                    {
                                        if (observe(front_distance, vehicles, k - 1, i))
                                        {
                                            targetLane = k - 1;
                                            flag0 = 1;
                                        }
                                    }
                                }
                            }
                        }
                    }
                    if (v.change_cd > 0)
                    {
                        flag0 = 0; //强制不变道
                    }
                    if (targetLane >= 0 && targetLane <= laneCount - 1 && flag0) {
                        v.isChangingLane = true;
                        v.targetLane = targetLane;
                        v.changeProgress = 0;

                        v.change_cd = 50;//刷新cd
                    }
                    else {
                        v.haschanged = true;
                    }
                }
            }
            if (v.isChangingLane && !v.isbreak) {
                int targetY = laneHeight * v.targetLane + (int)(0.5 * laneHeight) + 1;
                int currentY = laneHeight * v.lane + (int)(0.5 * laneHeight) + 1;

                int yDifference = targetY - currentY;
                yDifference = laneHeight;
                double stepY = (yDifference * v.changeSpeed) / 100;
                if (v.y < targetY)
                {
                    v.y += stepY;
                }
                else
                {
                    v.y -= stepY;
                }
                v.changeProgress += v.changeSpeed;
                if (v.changeProgress >= 50)
                {
                    v.lane = v.targetLane;
                }
                if (v.changeProgress >= 100 || v.y == targetY) {
                    v.y = targetY;
                    v.lane = v.targetLane;
                    v.isChangingLane = false;
                    v.haschanged = true;//
                }
            }
            if (!turn_will && v.speed < v.speed0 && !v.isbreak)
            {
                v.isAccelerating = true;
            }
            if (turn_will && flag0 == 0 && !v.isAccelerating && !v.isbreak)
            {
                v.isAccelerating = true;
            }
            if (v.isAccelerating && !v.isbreak)
            {
                if (v.speed > front_speed && turn_will)
                {
                    v.speed -= v.deacceleration;
                    friction += v.deacceleration * v.car_mass * 10;
                }
                else if (v.speed < v.speed0)
                {
                    v.speed += v.acceleration;
                    friction += v.acceleration * v.car_mass * 10;
                }
                if (v.speed > v.speed0)
                {
                    v.isAccelerating = 0;
                }
                if (turn_will && v.speed <= front_speed)//减速停止
                {
                    v.isAccelerating = 0;
                }
            }
            v.change_cd--;//cd减小
            vehicles[i] = v;
        }
        // 移除离开车辆        

        settextstyle(20, 0, L"Arial");
        wchar_t info[256];
        swprintf_s(info, L"桥长：%.0fm    桥宽：%.0fm    桥宽放大率：%.1f", bridge.bridgeLength, bridge.bridgeWidth, bridge.widthScale);
        friction = 0;
        outtextxy(10, 10 + windowHeight, info);
        wchar_t info2[256];
        swprintf_s(info2, L"当前车辆数：%d    事故数：%d    小车生成数：%d    卡车生成数：%d", cnt_car, cnt_crash, cnt_smallcar, cnt_bigcar);
        outtextxy(10, 30 + windowHeight, info2);
        wchar_t info3[256];
        swprintf_s(info3, L"事故率：%.2f %c    桥梁承重：%.2f 吨", crash_rate, '%', pressure);
        outtextxy(10, 50 + windowHeight, info3);

        settextstyle(40, 0, L"Arial");
        wchar_t info4[256];
        swprintf_s(info4, L"时间：%.0fs", time);
        outtextxy(windowWidth - 200, 20 + windowHeight, info4);

        vehicles.erase(remove_if(vehicles.begin(), vehicles.end(), [windowWidth](const Vehicle& v) { bool flag = (v.x <0 || v.x> windowWidth || (v.isbreak && v.breakperiod >= 4)); if (flag)cnt_car--;  return flag; }), vehicles.end());
        //remove_if:遍历所有车辆，将不需要删除的车辆移至前方，将需要删除的移至后方，返回一个分界点值，erase删除从分界点到末尾的值

    // 绘制车辆
        for (const auto& v : vehicles) v.draw();

        Sleep(20);//ms
        time += 0.02;
        pressure_sum += pressure;
        friction_sum += friction;
    }
    closegraph();
    average_pressure = pressure_sum / (time * 50);
    average_friction = friction_sum / (time * 50);
    ofstream outFile("statistics.csv");
    outFile << "桥长：" << bridge.bridgeLength << "米" << endl;
    outFile << "桥宽：" << bridge.bridgeWidth << "米" << endl;
    outFile << "车道数：" << laneCount << "条" << endl;
    outFile << "经过时间：" << time << endl;
    outFile << "生成小车数：" << cnt_smallcar << endl;
    outFile << "生成大车数：" << cnt_bigcar << endl;
    outFile << "事故数：" << cnt_crash << endl;
    outFile << "事故率：" << setprecision(2) << crash_rate << "%" << endl;
    outFile << "每分钟平均事故数：" << setprecision(6) << 60 * cnt_crash / (time) << endl;
    outFile << "桥梁平均承重：" << setprecision(2) << average_pressure << "吨" << endl;
    return 0;
}

